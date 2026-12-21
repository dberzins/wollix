// check_wasm_imports.mjs - the packaged bare-WASM modules import exactly what
// the JS host provides, with the parameter count it takes, and export what
// the host reads from them.
//
// Usage: node check_wasm_imports.mjs <host.js> <module.wasm>...
//
// For every module: the `env` imports are exactly abort and puts (puts
// carries WLX_ERROR_PRINT to the browser console; a module that defines
// puts itself would be mute), every `wlx` and `env` import is a member of
// the host's wlxImports / envImports table, no other import module
// appears, and each function import takes as many parameters as its host
// member declares (a C import that gains a parameter would otherwise reach
// a host function that ignores it). The host tables are read by their
// layout in wollix_wasm.js: a table opens at `    const <name> = {` and
// closes at the first line that is exactly `    };`, its members start at
// eight spaces as methods, `name(params) {`, and a member's parameter list
// may span lines. A table with no members found fails the check, so a
// layout change cannot pass it vacuously. The module's parameter counts
// come from its type and import sections (the JS API reports an import's
// kind only). Every `instance.exports.<name>` the host reads must be one of
// the module's exports. Exits non-zero on any mismatch.

import { readFileSync } from "node:fs";

const ENV_EXPECTED = ["abort", "puts"];

// name -> declared parameter count, for every member of one host table.
function hostTable(lines, name) {
    const open = lines.indexOf(`    const ${name} = {`);
    if (open < 0) throw new Error(`host table ${name} not found`);
    const members = new Map();
    for (let i = open + 1; i < lines.length; i++) {
        if (lines[i] === "    };") return members;
        const m = /^ {8}([A-Za-z_$][\w$]*)\s*([(:])/.exec(lines[i]);
        if (!m) continue;
        if (m[2] === ":") { members.set(m[1], null); continue; }
        // The parameter list: from this line's "(" to its matching ")".
        let text = lines[i].slice(lines[i].indexOf("(") + 1);
        for (let j = i + 1; !text.includes(")") && j < lines.length; j++) text += " " + lines[j];
        const params = text.slice(0, text.indexOf(")")).split(",").map((p) => p.trim()).filter((p) => p !== "");
        members.set(m[1], params.length);
    }
    throw new Error(`host table ${name} has no closing line`);
}

// "module.name" -> parameter count, for every function import of a module.
function importParamCounts(bytes) {
    let pos = 8;                                   // magic and version
    const u32 = () => {
        let r = 0, shift = 0, b;
        do { b = bytes[pos++]; r |= (b & 0x7f) << shift; shift += 7; } while (b & 0x80);
        return r >>> 0;
    };
    const str = () => {
        const n = u32();
        const s = new TextDecoder().decode(bytes.subarray(pos, pos + n));
        pos += n;
        return s;
    };
    const limits = () => { const flag = bytes[pos++]; u32(); if (flag & 1) u32(); };
    const types = [];
    const counts = new Map();
    while (pos < bytes.length) {
        const id = bytes[pos++];
        const size = u32();
        const end = pos + size;
        if (id === 1) {                            // type section
            for (let n = u32(); n > 0; n--) {
                if (bytes[pos++] !== 0x60) throw new Error("type section: not a function type");
                const params = u32(); pos += params;   // one-byte value types
                const results = u32(); pos += results;
                types.push(params);
            }
        } else if (id === 2) {                     // import section
            for (let n = u32(); n > 0; n--) {
                const mod = str(), field = str(), kind = bytes[pos++];
                if (kind === 0x00) counts.set(`${mod}.${field}`, types[u32()]);
                else if (kind === 0x01) { pos++; limits(); }   // table
                else if (kind === 0x02) limits();               // memory
                else if (kind === 0x03) pos += 2;               // global
                else throw new Error(`import section: unknown kind ${kind}`);
            }
        }
        pos = end;
    }
    return counts;
}

const [hostPath, ...wasmPaths] = process.argv.slice(2);
if (!hostPath || wasmPaths.length === 0) {
    console.error("usage: node check_wasm_imports.mjs <host.js> <module.wasm>...");
    process.exit(2);
}

const hostSource = readFileSync(hostPath, "utf8");
const hostLines = hostSource.split(/\r?\n/);
const hostReads = [...new Set([...hostSource.matchAll(/instance\.exports\.([A-Za-z_$][\w$]*)/g)].map((m) => m[1]))];
if (hostReads.length === 0) {
    console.error("check_wasm_imports: the host reads no module export");
    process.exit(1);
}
const host = { wlx: hostTable(hostLines, "wlxImports"), env: hostTable(hostLines, "envImports") };
let failures = 0;
for (const [mod, members] of Object.entries(host)) {
    if (members.size === 0) {
        console.error(`check_wasm_imports: no members found in the host's ${mod} table`);
        failures++;
    }
}

for (const path of wasmPaths) {
    const bytes = readFileSync(path);
    const module = new WebAssembly.Module(bytes);
    const imports = WebAssembly.Module.imports(module);
    const exported = new Set(WebAssembly.Module.exports(module).map((e) => e.name));
    const params = importParamCounts(bytes);
    const env = imports.filter((i) => i.module === "env").map((i) => i.name).sort();
    const wlx = imports.filter((i) => i.module === "wlx").map((i) => i.name);
    const name = path.split("/").pop();
    const problems = [];
    if (env.join(",") !== ENV_EXPECTED.join(",")) {
        problems.push(`env imports [${env.join(", ")}], expected [${ENV_EXPECTED.join(", ")}]`);
    }
    for (const want of hostReads) {
        if (!exported.has(want)) problems.push(`exports no ${want}, which the host reads`);
    }
    let checked = 0;
    for (const i of imports) {
        if (!(i.module in host)) { problems.push(`import from unknown module ${i.module}.${i.name}`); continue; }
        if (!host[i.module].has(i.name)) { problems.push(`${i.module}.${i.name} missing from the host table`); continue; }
        if (i.kind !== "function") continue;
        const want = params.get(`${i.module}.${i.name}`);
        const got = host[i.module].get(i.name);
        if (got === null) {
            problems.push(`${i.module}.${i.name}: the host member is not a method, so its parameters cannot be counted`);
        } else if (want !== got) {
            problems.push(`${i.module}.${i.name} takes ${want} parameters in the module, ${got} in the host`);
        } else {
            checked++;
        }
    }
    if (problems.length > 0) {
        failures += problems.length;
        for (const p of problems) console.error(`check_wasm_imports: ${name}: ${p}`);
    } else {
        console.log(`check_wasm_imports: ${name}: env [${env.join(", ")}], wlx ${wlx.length} (host ${host.wlx.size}), ${checked} parameter counts match, the host's ${hostReads.length} exports present`);
    }
}
process.exit(failures === 0 ? 0 : 1);
