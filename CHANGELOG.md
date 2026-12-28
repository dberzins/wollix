# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/),
and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Changed (Breaking)

- **The editor's state types are internal.** `WLX_Editor_State`,
  `WLX_Text_Edit_State` and `WLX_Thumb_Drag` leave the public part of the
  headers. No public function takes one, so only code that reached into an
  editor's kept state is affected.
  - **Migration:** read the caret, the selection and the visible lines
    through the editor's `.out_view`, and set the selection or scroll to a
    place through its `.request` (both under Added).
- **Web: in an iframe the application takes keys only while its canvas has
  the focus.** It used to take every key once the frame had the focus, and
  it kept Tab, so a keyboard user could not leave. A framed canvas now joins
  the page's Tab order, gets keys once it is clicked or tabbed into, and Tab
  leaves it past the first and last widget. The wheel scrolls the page where
  nothing in the application would move, and touch pans the page until a tap
  (both under Added). A page that focuses the frame from its own control
  still lands in the application.
  - **Migration:** `data-wlx-page="whole"` on the canvas keeps the full-page
    behaviour.
- **Raylib: the adapter drains Raylib's key queue.** It takes every press from
  `GetKeyPressed()` after each poll it sees, so none is lost between two frames,
  as it already took typed characters from `GetCharPressed()`. An application
  that reads the queue itself gets what Wollix has not taken, which is nothing
  most of the time. When the application reads first, Wollix reads those presses
  from Raylib's key state, as it did before, and a quick tap inside one frame is
  lost to it.
  - **Migration:** read keys through Wollix (`wlx_is_key_pressed`), or with
    Raylib's `IsKeyPressed`, which is unaffected.
- **`WLX_WIDGET_STATE_FIELDS` has two more fields,** `bool take_focus` and
  `bool *out_focused`. A custom widget that embeds the macro and has a field of
  its own with one of these names does not compile any more ("duplicate member").
  One that has none compiles, and the two options do nothing on it yet.
  - **Migration:** remove the field of your own. Add
    `wlx_take_focus_flag(opt.take_focus)` to the flags of the widget's query, and
    call `wlx_report_ring(ctx, &inter, opt.out_focused)` after it.
- **Option structs have new fields in between.** It matters only to C code that
  fills one by position (`{ 0, 0, 1, ... }`): every value after a new field lands
  one or more fields early. The structs are those of the button, label, checkbox,
  toggle, radio, slider, image, dropdown, menu, menu item, menu button, inputbox
  (with the textarea) and editor, and of the layout, grid, auto grid, scroll
  panel, titled panel and overlay.
  - **Migration:** name the fields, as the widget calls do.

### Added

- **The editor reports its caret and what it shows.** `.out_view` on
  `wlx_editor` points at a `WLX_Editor_View` that every call fills: the
  caret and the selection, the caret's line and its first byte, the number
  of lines, and the first and last visible line. Offsets lie in the
  document as the call returns it, on a grapheme cluster boundary, even
  when the document shrank behind an unfocused editor. Reading them costs
  no pass over the document.
- **An application can tell the editor where to go.** `.request` on
  `wlx_editor` points at a `WLX_Editor_Request`: set the selection, bring a
  range into view, or both. The call applies it in that frame and zeroes
  it.
  - It works in the editor's first frame, without the focus, and in a
    read-only editor. A jump costs what paging costs, at any document size.
  - `WLX_EDITOR_REVEAL_NEAREST` scrolls the least distance that shows the
    whole range, `WLX_EDITOR_REVEAL_CENTER` centres it; both work sideways
    too, and leave the view alone when the range already shows.
  - Setting the selection never scrolls, and a reveal never moves the
    caret.
  - A reveal in an editor that has no room for text waits until it has.
- **The editor can mark search hits.** `.span_back_color` (with
  `.span_back_color_user`) on `wlx_editor` paints behind spans of the text. It
  takes the same kind of callback as `.span_color` and works beside it.
  - Marks show without the focus, lie under the selection, and never change how
    the text itself is drawn.
  - A hit inside a grapheme cluster marks the whole character.
  - The cost follows the text in view, not the document or the number of hits.
- **An application can focus a widget.** `.take_focus` is an option on every
  widget that can hold the keyboard focus: a search field on Ctrl+F, the editor
  again on Escape, a form's first field. Custom widgets and interactive
  containers ask with `WLX_INTERACT_TAKE_FOCUS`.
  - The focus moves at the start of the next frame, so the key that led to the
    request is not read by the new widget.
  - The option left on asks once, so the user can go elsewhere. It asks again when
    the widget was disabled or not drawn in between.
  - A click at the same moment wins, and a drag or a text selection finishes
    first.
- **Web: an application can keep its shortcuts from the browser.** Ctrl+F opened
  the browser's find bar beside the application's own, and the bar took what was
  typed next. `wlx_wasm_keep_shortcut(WLX_KEY_F)`, once at start, keeps Ctrl+F for
  the application; `WLX_KEY_F3` keeps F3.
  - An entry covers the key with Shift too, and never stops it from typing.
  - C, X and V stay with the browser, which needs them for the clipboard.
  - Without the call nothing changes.
- **An application can show the right command key.** `wlx_command_is_super` is true
  where shortcuts use Cmd, so a menu or a hint can say "Cmd+F" on a Mac and "Ctrl+F"
  elsewhere, in native and web builds.
- **Web: a canvas can share its page with other HTML.** `data-wlx-page="shared"`
  on the canvas (the default in an iframe) makes it one control of the page. HTML
  fields beside it take typing, Space and the arrows on the page's buttons work,
  and Tab moves into the canvas and out of it again.
  - A focused editor keeps Tab: Escape, then Tab, leaves it. An open popup keeps
    its own ring, and Escape closes it.
  - The wheel scrolls the application only where a list or an editor would
    move. At its end, over the rest of the canvas and with Ctrl held, the page
    scrolls or zooms.
  - Touch pans the page until a tap on the canvas. From then on the canvas takes
    every touch, until it loses the keyboard or a press lands elsewhere.
- **A backend can learn what the next frame would do with Tab and the wheel.**
  The optional `set_input_claims` callback, the table's last member, receives a
  `WLX_Input_Claims` from `wlx_end` when it changes. It says whether the next Tab
  and Shift+Tab would stay inside, and which ways a wheel would move a scrollable
  under the pointer. It is for a platform that shares its page with other content.
  - A table that leaves it `NULL` computes nothing and behaves as before; the
    contract version stays 3.
- **Every widget says whether it has the focus.** `.out_focused`, so far an option
  of the text fields, is on every widget that can hold the keyboard focus:
  button, checkbox, toggle, radio, slider, dropdown, menu item and menu button.
  An application can colour the button that Enter would press, or remember it for
  the next visit, without building the button itself. The text fields report what
  they did, whether they take typing.
  - A custom widget that embeds `WLX_WIDGET_STATE_FIELDS` has the option too, and
    has to report for it (see Changed (Breaking)).
- **An application can draw shapes and textures between its widgets.**
  `wlx_draw_rect`, `wlx_draw_rect_lines`, `wlx_draw_rect_rounded`,
  `wlx_draw_rect_rounded_lines`, `wlx_draw_line` and `wlx_draw_texture` draw as
  the widgets do: in their order, inside the panel's clip and on the overlay they
  are called in. A custom widget no longer has to call the backend itself, which
  drew under the whole interface.
  - The arguments are taken as they are. The colours and the opacity
    (`wlx_opacity`) are the caller's.
  - A box with a side below 0, an outline of 0 and a texture that is not loaded
    draw nothing. A roundness below 0 is a square corner.
- **Text that does not fit can end in an ellipsis.** `.text_overflow =
  WLX_TEXT_OVERFLOW_ELLIPSIS` on a label, button, checkbox, toggle, radio, dropdown,
  menu and menu button makes the text one line and ends it with `...` where it is
  cut. A dropdown and a menu pass it to their rows, and a submenu takes its
  parent's. Without the option a text is cut as before.
  - `wlx_draw_text_in` does the same for a custom widget: one line of text in a
    box, aligned as a label's, with the mark or without.
  - The mark is `WLX_TEXT_ELLIPSIS`, which an application can define as `…` for
    fonts that have it.
- **An image can be shown upside down.** OpenGL, and so Raylib, stores a render
  texture's rows bottom up, and an application had to draw one into a second
  texture before `wlx_image` showed it the right way. `.flip_y` on `wlx_image`
  and `.texture_flip_y` on a label and a button turn it over; the alignment and
  the crop go by the picture as it is seen.
  - A backend is handed a negative source height for it, which draws the rows
    bottom up with `src.y` still the top edge of the region. Raylib, SDL3 and the
    web follow it. **A custom backend** has to learn it before an application on
    it can use the option. Nothing sends one unless the application asks, by the
    option or by a negative `src.h` in `wlx_draw_texture`, and no contract version
    changes.
- **A custom widget can tell a key press from a click.** `by_key`, last in
  `WLX_Interaction`, is true when `clicked` came from Enter or Space. A widget
  that asks where it was clicked, such as a stepper with a "less" and a "more"
  side, no longer reads the pointer's place for a key.
- **A backend can say the keyboard is elsewhere.** `keyboard_away` on
  `WLX_Input_State`, while true, drops the focus ring and lets go of a field being
  typed in, and a request for the focus waits until it is false again.
  - It sits in padding: no other field moves, and the struct keeps its size.
    False, as zeroed input has it, means what it always did.

- **Arrow keys: `.arrow_nav`.** With this option on a layout, a grid, a scroll panel,
  a titled panel or an overlay, the arrow keys move the keyboard focus among
  everything inside, so a game's menu works without a mouse. Up and Down go from row
  to row and around at the ends, Left and Right stay in the row, and a scroll panel
  is gone through row by row. Off by default.
  - The first arrow shows the outline without moving it: where it was last, or on
    the widget clicked last.
  - Text fields and sliders keep the arrows they use. In such a container a slider
    leaves Up and Down to the focus. A custom widget keeps Left and Right with the
    new flag `WLX_INTERACT_HOLD_LEFT_RIGHT`.
  - An arrow that moved the focus is not reported by `wlx_is_key_pressed` in that
    frame. One that did nothing still is.
- **Raylib: a gamepad presses keys.** After `wlx_raylib_set_gamepad_nav(0, ...)` the
  D-pad and the left stick are the arrow keys, A is Enter, B is Escape, and the
  shoulder buttons are Shift+Tab and Tab. A held direction repeats. With
  `.arrow_nav` on its containers, a menu works from the gamepad. Off by default.
  - `wlx_raylib_wait_frame` wakes for these presses. While a gamepad is connected it
    looks for them in short sleeps instead of blocking, and returns once a second.
  - What is held as the gamepad is switched on, or as the window comes to the front,
    does nothing until it is let go. In the background a gamepad does nothing at all.
- **Steppers: `wlx_stepper` and `wlx_stepper_int`.** One value between two arrows, in
  a row that looks like a button: an entry of a list, or a whole number with
  `.min_value`, `.max_value` and `.step`. Left and Right step, Enter and Space step
  forward, Home and End go to the ends, and the mouse steps on the arrows. Up and
  Down stay with the focus, so a settings page works from the keyboard and from a
  gamepad.
  - A step that would pass an end stops on it. The next one goes around with
    `.wrap_around`, on for a list and off for a number. A held key stops at the end
    and goes around when it is pressed again.
  - `.value_width` sets the width of the value with its arrows, half of the row
    otherwise.
- **An application can answer the user with sounds in one place.** `wlx_feedback`,
  read after the frame's last widget, says what the user did: a key moved the focus
  (`focus_moved`), something was clicked (`activated`), or a widget got a new value
  (`changed`). It covers the built-in widgets, containers with `.interact` and
  widgets of the application's own.
  - One action sets one flag, in one frame: a slider reports the first new value of a
    drag, not every one.
  - What the application or a popup does by itself sets none, and neither do typing,
    scrolling, Escape and disabled widgets.

### Changed

- **Scroll panels follow the keyboard focus.** Tab went only through the rows in
  view, so a list showing 3 of 10 could not be used without a mouse. Now every row
  is a Tab stop, and the panel scrolls to the widget the ring moves to, as little as
  needed, in the same frame. Panels inside panels all scroll. `.take_focus` on a
  widget out of view shows it too. All panels do this, also the list of a dropdown
  and the panes of a split.
  - `.follow_focus = false` on a scroll panel brings the old behaviour back: the
    panel stays, and Tab skips what is out of view. A dropdown and a split have no
    such option.
  - `wlx_list_clipper_begin` in such a panel gives two rows more at each end than
    show, so that Tab finds the next one.
  - An application that scrolled its panel to the focused widget itself can drop
    that code. Tab past a long list now takes as many steps as it has rows, where it
    took as many as were in view.
  - A click scrolls nothing. What a `.clip` layout crops away is still skipped.
- **Dropdowns and menus work with the keyboard alone.** Enter or Space opened them and
  left the ring on the button, and only Tab went through the rows. Now the ring goes
  to the selected option or to the first item, Up and Down move it, and when the
  popup closes the ring is back where it was opened. It needs no option.
  - A second Enter chooses that option or item, where it closed the popup again.
  - An open popup uses Up and Down up, so `wlx_is_key_pressed` does not report them.
    An application that moves a highlight of its own through a list gets them only
    while a text field outside the popup is being typed in, as in a list of
    completions. A slider in a menu keeps only Left and Right.
  - Right opens a submenu and Left closes it. A Left or Right that did so is not
    reported by `wlx_is_key_pressed` in that frame.
  - The button's `.out_focused` therefore turns false as a key opens the popup, where
    it stayed true until the first Tab.
  - Your own `.take_focus` in the frame in which it opens or closes comes first.
  - A menu that opens while someone types in a text field leaves the typing there,
    and all keys but Tab with it: Escape leaves the field and closes the menu. Once
    the focus has been in the menu, the typing goes on when it closes.
- **Enter and Space with Ctrl, Alt or Super held are the application's.** Alt+Enter
  for fullscreen also pressed the focused button, or the one under the pointer,
  took the focus from a single-line field, and added a line to a textarea or an
  editor, and the application could not prevent it. No widget reacts to those
  presses now. The application reads them as before, with `wlx_is_key_pressed` and
  `wlx_mod_down`.
  - Ctrl+Enter, Alt+Enter and Super+Enter no longer insert a line break. Enter and
    Shift+Enter do.
  - The auto-repeat follows the press: Enter still held after Ctrl is let go
    inserts nothing.
- **The input contract says which modifiers a key press is read with.** A frame's
  `modifiers` are the ones its key presses were made with; a backend ends a
  frame's presses at a modifier change and gives the rest, with the text typed
  after them, to the next frame. A key pressed and let go within the frame may
  be reported pressed and not down. A frame also keeps its presses in the order
  they were made: it carries a run of presses that type text (a letter, a digit
  or Space, without Ctrl or Super), or one press that types no text and no text
  at all, and no key twice.
  The three adapters follow it (under Fixed). `WLX_Input_State` keeps its layout,
  and no contract version changes: a custom backend that reads the modifiers per
  frame behaves as before.
- **The backend contract says who rounds a text position.** `draw_text`'s `x` and
  `y` may fall between device pixels, as they always could. A backend whose text
  has to start on a whole pixel floors them itself, and leaves a position that is
  on a pixel already where it is. Raylib and SDL3 follow it (under Fixed). No
  signature and no contract version changes: a custom backend draws as before.
- **Thin outlines and lines look the same everywhere.** A square or rounded
  outline below 1 px is drawn 1 px wide and fainter to match. Circles and lines
  now follow the same rule, and so does a border whose sides differ: a circle's
  0.5 px border was broken and at full brightness on Raylib and SDL3, a line of
  0 px still showed on SDL3 and the web, and a text field's own 0.5 px border
  lost one or more of its sides, or showed them at full brightness, once one of
  them was switched off (`.border_width_left = 0`). A circle's outline is never
  thicker than its radius: one of 50 px in a 40 px box left its box on SDL3 and
  stopped the application in a browser. A backend is handed no outline or line
  below 1 px, and no ring with a negative inner radius.
- **Raylib keeps key presses and typed text past its old limits as SDL3 does.**
  A press past the 64 waiting for frames is read from Raylib's key state, where
  it was dropped, and the text typed before a frame waits for it up to the 127
  bytes one frame carries, where 64 characters did. Only presses and text piled
  up inside one frame reach either.
- **The project has a site at https://wollix.lv.** A front page at the root says
  what Wollix is and runs the demos in place; the live dashboard moved from the
  root to https://wollix.lv/dashboard/ and the gallery is at
  https://wollix.lv/gallery/. The old https://dberzins.github.io/wollix/
  addresses redirect to the same paths at wollix.lv, so the old root, the
  dashboard's, now opens the front page. `make wasm-site` packages the dashboard
  into `dist/wasm-demo/dashboard/`, and `make pages-site` assembles the whole
  site, the front page included.

### Fixed

- **A slider with one possible value keeps it.** With `.min_value` equal to
  `.max_value` a press moved the value above both for a frame, by up to 1, and the
  next frame put it back.
- **A slider without a value returns false,** as documented. With a `value` of NULL,
  which is reported, and a range without 0 it returned true in every frame.
- **Raylib: a round widget is round with few segments.** `.rounded_segments` is
  the number for a corner, and a square box at roundness 1 took it for the whole
  circle: with 8 it was an octagon. A circle now has at least 16, as SDL3 already
  drew it. No built-in theme asks for fewer.
- **Raylib and the web: a thick rounded outline keeps its round corners.** An
  outline thicker than its corner radius came out square on the outside on Raylib,
  and one of twice the radius on the web. The outer corner now keeps its radius, as
  on SDL3 and as the backend contract says; only the inner one is sharp.
- **Raylib: a see-through outline too thick for its box is even.** Its sides
  overlapped and were darker there. Such an outline fills its box, as on SDL3 and
  the web.
- **Layouts with content-sized slots and a gap no longer grow on every frame at 125,
  150 or 175 % display scale.** At these scales a gap such as `.gap = 1` is not a
  whole number of device pixels, and the slots around it were. A slot sized to its
  content came out a fraction too large, its widget reported that height back, and
  the next frame rounded it up: a column of two labels got a pixel taller with every
  frame. New in v0.11.0. A layout's gap is now rounded to whole device pixels.
  - At these scales slots move by up to half a device pixel for each gap before
    them. In a row of fixed sizes that adds up, so one that filled its box exactly
    can come out a few pixels longer. Slots that share the space take the difference.
  - At 100 and 200 % a gap of whole units stays as it is. A gap with a fraction is
    rounded at 100 % too: 0.5 is 1. `wlx_rect_divide` does the same.
- **Text keeps its last letter at these scales.** Where the same slot came out too
  small, a label, button, checkbox or toggle lost the end of its text or wrapped it
  onto a second line. Rounding in a sum's last bit could do it without a gap too.
- **Raylib: text is sharp wherever it lands.** Centred text starts on a half pixel
  whenever a slot and its line differ in parity, and vertical centring is the
  default. Raylib drew it there: a smooth font went soft, and a pixel font could
  have a row or column of a letter doubled or missing, depending on the graphics
  driver. Each run of text now starts on a whole device pixel, as on SDL3.
  - Text moves up or left by less than a pixel, at a scale of 1.0 too. The caret,
    the selection and underlines do not, so they can sit up to a pixel off it.
  - In an editor with `.span_color`, a font drawn at another size than its atlas
    can show a gap up to a pixel off at a colour edge, since each coloured piece
    starts on a whole pixel. Load the atlas at the size it is drawn at to avoid
    it.
- **SDL3: a thick border on a rounded widget has its full width.** Wider than its
  corner's radius, it stopped at that radius, and one that should have filled the
  widget left a hole.
- **SDL3: text does not slip a pixel at fractional display scales.** At scales such
  as 1.5 and 1.75, some text placed exactly on a pixel was drawn one pixel to the
  left or above it.
- **Key presses inside one frame are applied in the order they were made,** on
  every backend. A frame carries a set of presses and one text, and the core
  applies the text before Backspace, Delete, the arrows, Home and End, the
  command chords before the text, and walks the Tab ring at the frame's start.
  Presses made faster than the frames ran (a remote desktop, a test driver, a
  slow frame) were applied in that order: Backspace followed at once by x or a
  comma typed it and deleted it, an arrow between two letters moved after both,
  a comma typed before Ctrl+A was selected and replaced, Ctrl+A then Ctrl+X cut
  nothing, and Space then Tab on two buttons pressed the second button. A press
  that types no text now has a frame of its own, with no text: the text typed
  before it, or after it, by a key Wollix has no code for (punctuation, a
  keypad digit) or an input method, has a frame of its own too. Presses that
  type text still share one.
  - On the web, a key pressed twice inside one frame was one press, so three
    quick Backspaces deleted one character. Each press now counts.
  - Raylib finds each press's text by counting the keys that typed it, since its
    character queue does not interleave with its key queue. An auto-repeated
    character, a dead key or an input method's commit can throw the count off
    within one poll.
- **Raylib: a key pressed and released between two frames is no longer lost,
  and each press keeps its modifiers.** The adapter read presses from the key
  state and the modifiers when the frame ran: drawing every frame, a quick tap
  vanished, and Ctrl+F inside one frame read as F. Presses now come from Raylib's
  key queue, and the text typed after a press that waits for the next frame
  waits with it. Raylib does not report release order, so a modifier let go
  within the same poll as a later press still counts for it.
- **SDL3: a key pressed and released between two frames is no longer lost,
  and each press keeps its modifiers.** The adapter read presses from the polled
  key state and the modifiers when the frame ran: a quick tap vanished, and Ctrl
  let go just after F read as F. Presses now come from SDL's key events, with
  each event's modifiers; a press made with other modifiers waits for the next
  frame, which follows at once, and the text typed after it waits with it.
- **Web: a shortcut pressed and released before the next frame keeps its
  modifier.** The host wrote the modifiers held when the frame ran. So Ctrl+F
  let go quickly, or sent by a remote desktop or a test driver, reached the
  application as F, and Ctrl+Backspace as Backspace; F followed at once by Ctrl
  read as Ctrl+F. Each press now carries the modifiers it was made with.
- **Web: shortcuts use Cmd on a Mac,** an iPad and an iPhone: copy, cut, paste, undo,
  select all, and every shortcut read with `wlx_mod_command_down`. A web build took
  Ctrl on every system, and Cmd+C did not copy the selection.
  - Ctrl no longer works for them there, as in any Mac application.
  - `wlx_wasm_keep_shortcut(WLX_KEY_F)` keeps Cmd+F there.
  - Update `wollix_wasm.js` together with the headers. The host passes the platform in
    a new field, `WLX_Input_State.command_is_super`, and no other field moved.
- **Enter and Space press one button, not two.** With the focus outline on one
  button and the pointer resting on another, one press reached both: Enter on a
  dialog's "OK" pressed the button that had opened the dialog again, and Enter on
  a menu's first item closed the menu without choosing it. While an outline
  shows, the keys now go to the outlined widget alone. Without one they go to the
  button under the pointer, as before.
- **Web: a shortcut works more than once.** When a key moved the keyboard out of
  the page, to another window or to the browser's find bar, its release never
  came back. The key counted as held from then on, and the application was not
  told about its next press: Ctrl+F or F3 worked once. All keys are now let go
  when the page loses the keyboard.
- **Web: a key used with Cmd does not stay held on a Mac.** macOS does not report
  the release of a key let go while Cmd is down. The key counted as held, and its
  next press was lost: the first Left after Cmd+Left did nothing. Keys are now let
  go when Cmd comes up, and every press while Cmd is down counts.
- **Web: a second quick Tab leaves a shared page's Wollix at its last stop.**
  In a page Wollix shares, two Tabs inside one frame one stop from the end of
  the focus ring decided the second on where the focus was before the first,
  so the second wrapped back to the first stop instead of leaving to the
  page. Key presses now wait in the same queue as on SDL3 and Raylib, and a
  Tab runs the frames of those before it first.
- **Web: a context bound after another no longer keeps its text field
  engaged.** Binding a new context with `wlx_context_init_wasm` while the one
  before had a text field focused left the page's hidden text box focused, so
  typing went to no field. The binder now tells the page that no field has the
  focus, as it already did for the input claims.
- **Web: Ctrl+C with nothing to copy leaves the clipboard alone.** Once a page had
  copied or pasted a text, every later Ctrl+C or Ctrl+X that copied nothing put
  that old text on the system's clipboard, over what the user had copied in another
  application. It happened with nothing selected, with a password selected and
  with no field focused. Text of the page selected beside the canvas could not be
  copied at all. The browser is now given only what the key just copied. Update
  `wollix_wasm.js`; the headers have not changed for this.
- **Web: the lowest `int` can be printed.** `snprintf` with `%d` and `INT_MIN`
  crashed the module.
- **Web: punctuation typed with no field focused stays with the application.**
  Firefox took `/` and `'` for its quick find, which then took the letters typed
  next. Letters and digits were kept already.
- **Tab no longer cuts off a press.** Pressing Tab while the mouse held a widget
  ended that press when the next stop was a text field: a slider or a scrollbar
  stopped following the pointer, and a button or a checkbox missed its click. Such
  a Tab is now dropped, and the press goes on. Tab to any other widget moves the
  outline during a press, as before.
- **The focus outline goes around the whole slider.** It was drawn around the track
  alone, and its right edge ran through the value beside it. The label and the value
  are now inside, as for the other widgets. The mouse still moves the thumb on the
  track only.
- **A click on the text of a clickable card or row counts again.** A `wlx_label` or
  `wlx_widget` in a container with `.interact` took its click, right click and hover,
  and so did one on a `wlx_get_interaction` area: the card did nothing where its text
  was. Broken since v0.8.0. Both now leave the pointer to whatever else is under it
  on their layer. On an overlay and in a menu they still stop a click from reaching
  what is below.
  - A label over a text field lets the click through as well, and the field takes the
    focus.
  - A label or `wlx_widget` drawn over a button on the same layer no longer shields
    it, as before v0.8.0. Use the button's `.disabled`, or put the cover on an overlay.
  - A label with a background in a clickable container no longer brightens by itself.
    The container shows the hover.
- **The dashboard's text is even on Raylib.** The same letter looked bold in one word
  and thin in the next. The demo loaded each font once, at 64 px, and Raylib shrank it
  for every text. Now it loads a font for each size it draws. The API reference
  explains it with a new example,
  [Loading fonts for Raylib](docs/API_REFERENCE.md#loading-fonts-for-raylib). The
  old one led to a milder form of the same when a font was used at several sizes.
- **A slider's number stands clear of the track.** It began right where the track
  ends, and the thumb touched it at the maximum. The gap, half the font size, was
  kept on the far side of the number. It now lies between the two, as between the
  label and the track. The track keeps its size in fonts whose digits are all
  equally wide. In a font with a narrow 1, such as Raylib's own, it is a little
  shorter, so that "-0.88" fits where "-1.00" was measured.
- **The wheel scrolls an editor while another field has the focus.** With the
  focus in a search field, the wheel over an editor or a textarea did nothing, or
  scrolled the panel around it. It now goes to what is under the pointer, as it
  did for scroll panels.
- **A wrapped editor no longer flashes a scrollbar when its text gets
  shorter.** Scrolled down, an editor with `.wrap` whose text was replaced by a
  shorter one, or lost lines until the rest fitted, drew one frame with the
  scrollbar and the text wrapped at the narrower width, then the next frame
  without. So did one that grew taller until its text fitted. The first frame
  now shows the text as it settles.
- **A wrapped editor shows lines of any length.** With `.wrap`, `wlx_editor`
  drew only the first 1,024 characters of a line. The rest stayed in the
  document and could be edited, but was not on screen: typing one paragraph of
  some 200 words ran into it, and a search hit after that point never showed.
  Every character now shows and can be reached, clicked, marked and jumped to.
  - A line longer than 3,072 bytes is laid out in pieces of about that length,
    so a frame costs the same however long the line is. The last row of a piece
    can end early.
  - `WLX_EDITOR_WRAP_PIECE_BYTES` sets that length at build time.
    `WLX_TEXT_LINE_MAX_UNITS` now concerns unwrapped lines only, so a build that
    raised it for wrapped text can drop that.
- **The caret is brought back into view in a very long line.** With the view
  scrolled more than about a thousand characters to the right of the caret,
  in a line of several thousand, an arrow key took an unwrapped `wlx_editor`
  to column 1024 instead of to the caret.
- **The horizontal scrollbar no longer covers the caret's line.** Ctrl+End,
  or any key that brought the first line wider than the editor into view,
  could leave the caret on the last row and the bar over it one frame later.
  The bar now appears in the same frame, and the view makes room for it.
- **A wrapped editor keeps its last row whole when its height changes.** At
  the document's end, a height changed by less than a row left the last row
  of a `.wrap` editor cut, or a gap below it, until the height changed by
  more.
- **A long run of flag emoji no longer slows the text widgets down.** Telling
  where one flag ends counted back to the first flag of the run, for every one
  of them: a jump into a line of 40,000 took a third of a second. It now counts
  256 flags back at most. In a longer run each flag after those is two
  characters, its halves, to the caret and to Backspace.
- **The caret's row shows whole in documents of millions of lines.** An
  unwrapped `wlx_editor` of two million lines could cut it by several
  pixels.
- **A wrapped editor measures less text when it lays text out.** Opening,
  resizing, jumping and typing measured up to 256 characters for every row,
  whatever the row held. Each row now asks for about what the row before it
  took: a third less text in a pane of 800 pixels, half as much in one of 500.
  This shows most on the web with the browser's default face, where measuring
  is most of such a frame.
- **A wrapped editor at rest measures no text.** With the view at the
  document's start and fewer lines than rows, every frame of a `.wrap` editor
  measured the visible text again to decide whether it needs a scrollbar. It
  now keeps the answer until something changes it, and a keystroke in a
  document that fits the editor no longer measures all of the text for it.

## [0.11.0] - 2026-12-12

The cleanup release: a smaller and more regular public API, fonts on the
web, and about fifty fixes. Getters drop `get_`, counts are `size_t`,
option structs declare only the fields their widget reads, and helpers
and types meant for the library itself are now internal. A custom backend
moves to contract v3, where one text pair takes byte spans. Most of these
breaks stop the build at the old name; a few change only behaviour, such
as the inputbox's `.wrap`, now off by default. Each is listed under
Changed (Breaking) with its migration. On the web, an application can
load its own fonts, text spacing is honoured, and paging through a long
document spends several times less on measuring text. `wlx_slot_rect`
gives a custom widget a layout slot of its own, and sliders work from the
keyboard. A Raylib loop that rests between frames answers a key sooner,
and SDL3 text no longer slows down with every page an application shows.
The API is not frozen yet: that waits for the release announced as the
1.0 candidate.

### Changed (Breaking)

- **List counts and the error count are `size_t`.** A count, or an
  index that can never be "none", is a `size_t`; a value that carries a
  "none" or "next" sentinel stays `int` (a dropdown's `selected`, a
  grid cell's `-1`).
  - `wlx_list_clipper_begin` and `wlx_list_clipper_height` take a
    `size_t item_count`, and `wlx_list_clipper_item_height` a `size_t`
    index.
  - `WLX_List_Clipper`'s `first`, `last` and `count` are `size_t`.
  - `wlx_error_count` returns `size_t`.
  - A negative `int` count used to be read as an empty list. Converted
    to `size_t`, it is now past `PTRDIFF_MAX`: `wlx_list_clipper_begin`
    reports `WLX_ERR_BAD_ARGUMENT` and builds no rows, and
    `wlx_list_clipper_height` returns 0.
  - **Migration:** loop with `for (size_t i = c.first; i < c.last; i++)`,
    and keep counts you pass in a `size_t`. An `int` loop variable is a
    sign-compare warning under `-Wextra`.
- **Getters drop `get_`, and shared constants drop a widget's name.**
  A call that only reads current state is named for what it returns
  (`wlx_last_rect`, `wlx_frame_time`); one that creates or claims
  something keeps its verb (`wlx_get_state`, `wlx_get_interaction`). A
  constant read by more than one widget is not named after one of them.

  | Before | After |
  |---|---|
  | `wlx_get_parent_rect` | `wlx_parent_rect` |
  | `wlx_get_scroll_panel_viewport` | `wlx_scroll_panel_viewport` |
  | `wlx_get_scroll_panel_offset` | `wlx_scroll_panel_offset` |
  | `wlx_get_opacity` | `wlx_opacity` |
  | `wlx_get_align_rect` | `wlx_align_rect` |
  | `WLX_INPUTBOX_CONTENT_PADDING` | `WLX_TEXT_FIELD_CONTENT_PADDING` |
  | `WLX_SCROLL_PANEL_DEFAULT_WHEEL_SCROLL_SPEED` | `WLX_WHEEL_SCROLL_SPEED` |
  | `WLX_EDITOR_MAX_LINE_UNITS` | `WLX_TEXT_LINE_MAX_UNITS` |
  | `WLX_Editor_Line_Index` (inside `WLX_Context`) | `WLX_Line_Index` |

  - **Migration:** rename the calls and constants as in the table. A
    build that defines `WLX_EDITOR_MAX_LINE_UNITS` to change the
    budget defines `WLX_TEXT_LINE_MAX_UNITS` instead: the old name is
    no longer read, and nothing reports it.
- **Five widget states are internal.** `WLX_Inputbox_State`,
  `WLX_Scroll_Panel_State`, `WLX_Dropdown_State`, `WLX_Menu_State` and
  `WLX_Tooltip_State` are defined only in the implementation now. No
  public function takes one; each is the record a widget keeps between
  frames.
  - **Migration:** code that reached into a widget's state through
    `wlx_get_state` with these types reads the widget's own outputs
    instead (its return value, `out_*` options, `wlx_last_rect`), or
    keeps its own state.
- **The sub-arena helpers are internal.** `wlx_sub_arena_init`,
  `_reserve`, `_alloc`, `_alloc_bytes`, `_reset`, `_destroy`, `_at` and
  `_bytes_at` now exist only in the file that defines
  `WOLLIX_IMPLEMENTATION`. They were documented as operations on
  `WLX_Sub_Arena`, the buffer behind each of the context's frame arenas,
  and any source file could call them. The type stays in the header,
  because `WLX_Context` embeds it.
  - **Migration:** there is no replacement, since they managed the
    library's own buffers. Code that kept data in a `WLX_Sub_Arena` keeps
    it in a growable array of its own.
- **`WLX_SHORT_NAMES` is removed.** The opt-in un-prefixed aliases
  (`layout_begin`, `button`, `slider` and the rest) doubled the names to
  document and test for a few saved characters. Defining the flag now
  does nothing.
  - **Migration:** spell the `wlx_` names (`layout_begin` becomes
    `wlx_layout_begin`), or keep the aliases you use as your own
    `#define`s.
- **Dead knobs, types and a debug flag removed.**
  - **Style constants:** `WLX_STYLE_ROW_HEIGHT`, `_BUTTON_HEIGHT`,
    `_INPUT_HEIGHT`, `_BORDER_WIDTH` and `_ROUNDNESS` had no reader.
    `WLX_STYLE_HEADING_FONT_SIZE` and `WLX_STYLE_CONTENT_PADDING` were read
    only by the gallery (and by a NULL-theme branch that never ran), so
    the gallery keeps its own. `WLX_SCISSOR_STACK_MAX` moves to the
    limits block, unchanged.
  - **Types:** `WLX_Scratch_Offsets` and `WLX_Scratch_Bytes` were unused.
  - **`WLX_MEMORY_DEBUG`** is gone: it printed every internal allocation.
    The allocation wrappers no longer take a site, so the header no
    longer uses `__FUNCTION__`. Defining the flag does nothing.
    `WLX_SLOT_MINMAX_REDISTRIBUTE`, already ignored, is no longer
    mentioned.
  - **Migration:** a define of a removed knob does nothing; delete it.
    For allocation counts build with `WLX_PERF`; for leaks use
    AddressSanitizer (`make test-asan`).
- **One mouse-button pair; `wlx_get_interaction` takes its call site;
  context setup without the wiping init.**
  - **Mouse buttons:** `WLX_Mouse_Button` (`WLX_MOUSE_LEFT`, `_RIGHT`,
    `_MIDDLE`) with `wlx_is_mouse_down(ctx, button)` and
    `wlx_is_mouse_pressed(ctx, button)` replace
    `wlx_is_mouse_right_down`, `_right_clicked`, `_middle_down` and
    `_middle_clicked`. They mirror the key queries, and the left button
    has them too.
  - **The interaction query:** `wlx_get_interaction(ctx, rect, flags)` is
    a macro that supplies `__FILE__` / `__LINE__`. The function is
    `wlx_get_interaction_impl`, for a custom widget that passes its
    caller's site.
  - **Context setup:** `wlx_context_init` is removed: a zeroed context is
    the starting point. `wlx_context_init_ex` becomes
    `wlx_context_set_allocators(ctx, cfg)`. It no longer zeroes the
    context, so calling it after the adapter's init no longer wipes the
    backend. After the first frame it is reported and ignored.
  - **Migration:**
    - `wlx_is_mouse_right_down(ctx)` becomes
      `wlx_is_mouse_down(ctx, WLX_MOUSE_RIGHT)`, and each `_clicked` form
      becomes `wlx_is_mouse_pressed`;
    - drop the `__FILE__, __LINE__` arguments of `wlx_get_interaction`,
      or call `wlx_get_interaction_impl` with a site of your own;
    - replace `wlx_context_init(&ctx)` with zeroing the context, and
      `wlx_context_init_ex(&ctx, &cfg)` with zeroing plus
      `wlx_context_set_allocators(&ctx, &cfg)` before the first frame.
- **The layout constructors are internal; one slot-style call; a plain
  `wlx_split_end`.**
  - **Internal now:** `wlx_create_layout`, `wlx_create_layout_auto`,
    `wlx_create_grid`, `wlx_create_grid_auto` and `wlx_get_slot_rect`
    were public, though only the begin / end calls build on them. Open
    layouts with the begin macros.
  - **`wlx_point_in_rect` is removed.** It converted its ints and called
    `wlx_rect_contains`.
  - **`wlx_grid_cell_style` is merged into `wlx_slot_style`,** which now
    styles the next slot of a linear layout or the next cell of a grid.
    Only "no layout open" is reported; a layout of either kind is
    valid.
  - **One rule for the pending style:** a new style replaces any pending
    one. `wlx_grid_cell` sets the next cell's style the same way, so a
    cell placed without a style now clears an earlier `wlx_slot_style`
    (it used to keep it).
  - **`wlx_split_end` is a plain function,** not a macro over
    `wlx_split_end_impl`. C callers do not change.
  - **Migration:**
    - open layouts with the begin macros;
    - `wlx_point_in_rect(px, py, x, y, w, h)` becomes
      `wlx_rect_contains(wlx_rect(x, y, w, h), px, py)`;
    - rename `wlx_grid_cell_style` to `wlx_slot_style`, and style a cell
      after its `wlx_grid_cell` (or pass the style to `wlx_grid_cell`);
    - a C++ caller of `wlx_split_end_impl` calls `wlx_split_end`.
- **`wlx_begin_immediate` is removed; every frame records and replays.**
  The opt-out sent draws straight to the backend during the frame. It
  skipped the replay that the slot offsets, the scissor clamps, the
  overlay layers and the frame-demand comparison rest on: under it,
  `wlx_frame_delay` always read 0, so the application never rested.
  `WLX_Context.immediate_mode` goes with it.
  - **Migration:** call `wlx_begin`. A backend receives the same calls,
    in order, inside `wlx_end`. A test that read the backend in the
    middle of a frame reads it after `wlx_end`.
- **Input state v3: `mouse_held` removed, and the struct re-packed.**
  `WLX_Input_State.mouse_held` was a legacy twin of `mouse_down` that no
  core path read. The fields are now grouped: mouse (the three buttons
  together), wheel, keys, committed text, composition. The size is
  unchanged.
  - **The web host** writes the new offsets, which the module asserts.
    Serve `web/wollix_wasm.js` with a module built from this release.
  - **The host** now reads the input block's address only from the
    module's exported `wlx_wasm_input_state` global, and no longer offers
    seven unused `env` math imports (`roundf` and the rest).
    `wlx_wasm_get_input_ptr` is removed.
  - **Migration:** stop writing `mouse_held`; a host that writes the
    struct by byte offset takes the new ones from `wollix_wasm.h`'s
    asserts.
- **Backend contract v3: one text pair, taking byte spans.**
  `WLX_BACKEND_CONTRACT_VERSION` is 3. `WLX_Backend.draw_text` and
  `measure_text` now take `(text, len)` byte spans, and are required.
  - **Removed:** the NUL-terminated pair, the `draw_text_slice` /
    `measure_text_slice` member names, and the core's fallback that
    copied spans for a table without the span pair.
  - **What a callback receives:**
    - a span is never NUL-terminated at `len`, and never `NULL` (an empty
      span is `("", 0)`);
    - `measure_text` always receives both output pointers.
  - **Member order:** the table lists its required callbacks first, then
    the optional ones.
  - **`wlx_begin` refuses a version 2 table** in every build. The core's
    own text functions keep their names: `wlx_draw_text` /
    `wlx_measure_text` take a C string, `wlx_draw_text_slice` /
    `wlx_measure_text_slice` take a span.
  - **The web host** (`web/wollix_wasm.js`) no longer provides the
    NUL-terminated `draw_text` / `measure_text` imports. Serve it with a
    module built from this release.
  - **Migration:**
    - a table that set `draw_text_slice` / `measure_text_slice` renames
      them to `draw_text` / `measure_text` and drops the NUL-terminated
      pair;
    - a table with only the NUL-terminated pair wraps each callback under
      the span signature, copying the span into a NUL-terminated buffer
      first (in the file that defines `WOLLIX_IMPLEMENTATION`,
      `WLX_CStr_Tmp` does this: a stack buffer, a heap one for long
      spans);
    - either way, set `.contract_version = WLX_BACKEND_CONTRACT_VERSION`.
- **Option structs declare only fields their widget reads.** Several
  fields did nothing, and the docs said so case by case. They are
  deleted, and the toggle's roundness now works.
  - **The toggle and the slider take the stroke group:** `border_color`,
    `border_width`, `roundness`, `rounded_segments`, shadow and glow
    (`WLX_STROKE_FIELDS`), not the whole border group. Their per-side
    border, `corner_radius`, `rounded_corners` and gradient fields were
    never drawn.
  - **The toggle honours `roundness`** for its track and its thumb. Unset
    is `1.0`, the pill it always drew; `.roundness = 0` draws a square
    switch.
  - **Deleted:**
    - `WLX_Split_Opt.second_back_color`: colour the second pane with
      `wlx_split_next(.back_color = ...)`;
    - the toggle's and the radio's `back_color`;
    - the tooltip's `content_align`;
    - `.overflow` on `wlx_layout_begin` and the grids, with
      `WLX_Layout.overflow`. `overflow` stays on every widget; it now
      belongs to the sizing fields (`WLX_WIDGET_SIZING_FIELDS`), not
      the placement fields.
  - **Migration:** delete the designator; none of these fields had an
    effect. For the split, move the colour to `wlx_split_next`.
- **The menu button's `menu_width` is `list_width`, and `0` means zero.**
  It joins the other `list_*` fields that style the button's list, and it
  follows the unset rule of the menu's own `width`. Unset (omitted, or
  `WLX_UNSET`) is the face's resolved width, as before. `0` is now a
  zero-width list; it used to mean the face's width.
  - **Migration:** rename `.menu_width = w` to `.list_width = w`. Where
    `.menu_width = 0` asked for the face's width, delete the designator.
- **The inputbox's `.wrap` is off by default and wraps only the body; a
  new `.label_wrap` wraps the label.** `.wrap` defaulted to `true` and
  reached both the multiline body and the label. A multiline
  `wlx_inputbox` now keeps each line on one row unless it asks for
  `.wrap = true`. A label too wide for its field wraps only under
  `.label_wrap` (default `false`); otherwise it is clipped at the field
  box. A single-line or password field still ignores `.wrap`.
  `wlx_textarea` presets `.wrap` and `.label_wrap`, so a textarea looks
  as before.
  - **Migration:** a multiline `wlx_inputbox` that relied on wrapping
    becomes `wlx_textarea`, or adds `.wrap = true` (and `.label_wrap =
    true` for a long label in a narrow field).
- **In a wrapped editor, HOME and END stay on the caret's visual row.**
  Under `.wrap`, `wlx_editor`'s HOME and END went to the start and the
  end of the caret's whole document line, several rows away on a wrapped
  paragraph. They now go to the start and the end of the row the caret
  is on, as in the textarea. END stops at the row's last caret position,
  before a soft break. Ctrl/Cmd+Home/End still go to the document ends,
  and an unwrapped editor is unchanged. Keyboard behaviour only; no code
  change is needed.
- **`wlx_radio` returns whether the selection changed.** It returned `true`
  for any click, including a click on the option already selected. It now
  returns `true` only on the frame its click changed `*active`, as
  `wlx_checkbox`, `wlx_toggle` and `wlx_slider` report a change. Migration:
  code that needs every click, the reselect included, compares `*active`
  with the option's index after the call instead.
- **A scrollbar thumb's drag state has one shape.** The thumb gesture
  fields of a widget's state become one embedded struct,
  `WLX_Thumb_Drag` (`active`, `offset`, `frozen_range`). Code that read
  an editor's directly renames:
  - `WLX_Text_Edit_State`, the editor's `caret`:
    `dragging_scrollbar` -> `vbar.active`, `sb_drag_offset` ->
    `vbar.offset`;
  - `WLX_Editor_State`: `dragging_hbar` -> `hbar.active`,
    `hb_drag_offset` -> `hbar.offset`, `hb_drag_content_w` ->
    `hbar.frozen_range`.

  A release now returns the whole struct to zero; the offset and the
  frozen range used to keep their last values.
- **The frame time is `wlx_frame_time`, and any source file can call
  it.** `wlx_get_frame_time` existed only in the file that defines
  `WOLLIX_IMPLEMENTATION`, so a timer in a widget written in another file
  had no frame time to read. It is now declared with the rest of the API
  as `float wlx_frame_time(const WLX_Context *ctx)`, with the same value.
  Migration: rename `wlx_get_frame_time` to `wlx_frame_time`.
- **`wlx_get_available_width` and `wlx_get_available_height` are
  removed.** They returned the size of the innermost layout's rect.
  Migration: `wlx_parent_rect(ctx).w` and `.h`.
- **`wlx_calc_cursor_position` is removed.** It returned where a caret
  would sit after the last byte of a text laid out like a label, and no
  widget used it. Migration: for one line, measure the text with
  `wlx_measure_text` and add its width to the line's x.

### Added

- **`wlx_slot_rect` and `wlx_rect_divide`: a slot of your own.**
  - **`wlx_slot_rect(ctx, ...)`** takes the next slot as a widget does and
    returns its rect, drawing nothing. `pos`, `span` and the slot
    paddings apply, and a set `width` / `height` places a sized rect in
    the slot. In a CONTENT slot it reports only the size it is given.
    It replaces opening a layout, calling `wlx_widget` and reading
    `wlx_last_rect` to get a rect to draw in.
  - **`wlx_rect_divide(r, orient, count, sizes, gap, out)`** divides a
    rect as a layout of the same slots would, with no context: for
    drawing that splits a rect itself, such as a chart's bars. CONTENT
    and FILL resolve as FLEX(1), and `sizes == NULL` divides equally.
- **The slider works from the keyboard.** Every enabled slider is now a
  Tab stop and draws the focus ring. While it holds the ring, Left/Down
  and Right/Up move it by one step, PageDown/PageUp by ten, and Home/End
  to `min_value`/`max_value`. A held key repeats, and a key that moves
  the value returns `true`, as a drag does. Keys never act on a hovered
  slider that does not hold the ring, and Enter and Space do nothing on
  it. The new `.step` sets the keys' step (`0` = a hundredth of the
  range); dragging stays continuous. Sliders join the Tab order of every
  form that has them.
- **`wlx_set_debug_warn_handler` routes a debug build's warnings.** A
  `WLX_DEBUG` build's warnings (a widget hit twice without an id push, a
  clipped widget, an option struct not built from its defaults) go to the
  receiver it installs, which can be set before the first frame. Without
  one they print through `WLX_ERROR_PRINT`, the sink contract errors use,
  so they also reach the console on bare WASM, where `stderr` printed
  nothing. The receiver was reachable only through the debug context's
  private struct, which does not exist before the first frame.
- **Fonts on the web.**
  - `wlx_wasm_font_load(path)` loads a font file served beside the page
    and returns its handle at once, for the theme's `font` or an option's
    `.font`, as `wlx_font_from_raylib` and `wlx_font_from_sdl3` do on the
    desktop. `wlx_wasm_font_unload` removes one. Until now the web host
    drew every face in the browser's sans-serif and ignored the handle.
  - The host fetches the file and builds the face from its bytes.
  - The host holds the first frame until the faces requested in
    `wlx_wasm_init` have loaded or failed, for at most three seconds,
    including a frame init asks for and one a Ctrl+C or Ctrl+X runs for
    the clipboard. A
    face that arrives later swaps in on the next frame, which the host
    wakes for, and text is measured again once.
  - A face that failed to load is reported once on the console, and draws
    in the default face.
  - A face whose glyph widths add up, a monospace face such as JetBrains
    Mono, takes the fast caret path: a page-sized move through a 10 MiB
    log spends about 1 ms measuring.
  - A module that loads no font imports none of the three new host
    imports (`font_load`, `font_unload`, `font_generation`).

### Changed

- **An input event asks for one frame after it, not two.**
  `wlx_frame_delay` compares a frame's held input with the previous
  frame's: the pointer position, the buttons and keys held, the modifiers
  and the composition string. Events count only on their own frame: a
  press, a wheel step, a key press or repeat, committed text.
  - Before, an event was counted again on the frame after it, because it
    had gone. That frame asked for a third that drew nothing new.
  - A keystroke now costs four frames instead of five, on every backend.
    A button press, a wheel step, an auto-repeat tick or an IME commit
    costs two instead of three.
  - Typing on the dashboard's Editor page, measured: 5.15 frames per
    keystroke before, 4.20 after. That is GPU work saved while the
    machine is shared with another busy application.
  - Nothing to change in an application. One that changes what it draws
    two frames after an input, without asking, needs `wlx_request_frame`,
    as for any change Wollix cannot see. `WLX_FRAME_CHECK` reports such
    a frame.
- **Raylib: a key reaches a waiting loop in about 2 ms, not 8.**
  While a frame is scheduled, as it always is with a text field focused
  (the caret's next blink), `wlx_raylib_wait_frame` sleeps in slices and
  looks for input after each. Raylib has no wait that input can end, so a
  key waited for the slice to end. The slice was 1/60 s, an average wait
  of 8.2 ms; it is now 1/240 s, 1.9 ms, measured with no more processor
  time (4.6 % of one core with a caret blinking, against 5.4 %).
  - The new `WLX_RAYLIB_WAIT_SLICE` sets it, before including
    `wollix_raylib.h`.
  - SDL3 and the web host already woke on input at once; on a quiet GPU
    this wait was the whole difference in typing latency between Raylib
    and SDL3.
- **Display text measures by bisection.** Labels, buttons and the
  other widgets outside the editor fit their text from a few prefix
  measures instead of one per character.
  - A label that fits costs one measure call a frame: a 40-character
    label goes from 41 calls to 2, with the line height.
  - A cut line or wrapped row is bisected. A 400-character label
    wrapped at 300 px goes from 423 calls to 110, and an unfocused
    200-character inputbox from 204 to 6.
  - A click or drag in a text field bisects its hit test the same way:
    16 measures a drag frame instead of 79.
  - The results are the per-character walk's exactly. Negative
    tracking and lines with a tab keep the walk.
- **The web host honours text spacing.** `WLX_Text_Style.spacing` was
  ignored on the web in both draw and measure, so tracked text was set
  differently there than on Raylib and SDL3: the dashboard's labels
  (+1 px) were tighter and its display figures (-1 px) looser. The module's text imports now carry it, and the host
  applies it as canvas `letterSpacing`.
  - **The gap rule:** one gap between characters, as Raylib's adapter
    does, so a measure adds `n - 1` gaps for `n` characters.
  - **Batched advances:** spaced text gets none from the host; the core
    measures each prefix through the spaced measure instead.
  - **Older browsers:** one without `letterSpacing` still ignores spacing.
  - Serve `web/wollix_wasm.js` with a module built from this release: the
    text imports take one more argument.
- **A slider that clamps its value returns `true`.** A value outside
  `[min_value, max_value]` was clamped and written back, but the call
  returned `false`, so the caller never learned its value had changed.
  That happens when an application narrows a slider's range below its
  current value. The call now returns `true` on that frame, as for any
  change. A NaN value is clamped to `min_value` the same way; it used to
  pass through unclamped. A reversed range (`min_value` above
  `max_value`) is now reported through the error surface; the value
  takes `max_value`, as before.
- **A scroll panel's `roundness` works on request.** The panel forced
  its roundness to 0, so `.roundness` did nothing, though `corner_radius`
  rounded it. It now rounds the fill and the border. An unset value is
  still 0, a square panel, not the theme's roundness. The scissor stays
  rectangular, so scrolled content can draw past a rounded corner.
- **`WLX_Perf_Arena_Stats.grow_count` counts growths where they happen.**
  It is now the number of times the arena's buffer was reallocated in the
  frame. Before, it was derived from the frame's start and end capacities
  by assuming a doubling from `WLX_DA_INIT_CAP`. That counted one large
  growth several times: a single 3000-byte request on an empty scratch
  arena reported 5. (`WLX_PERF` builds only.)
- **The Raylib measurement cache clears when the text environment
  changes.** A style transform or a content-scale change now clears it, at
  the next `wlx_process_raylib_input`. Its lookup, eviction and clearing
  come from one cache index in the core, which the SDL3 and web caches
  share.
- **Including an adapter header from C++ stops with a message.**
  `wollix_raylib.h`, `wollix_sdl3.h` and `wollix_wasm.h` were documented
  as not includable from C++ but carried `extern "C"` guards, and a C++
  file that included one failed deep inside it on an implementation
  internal. Each now stops at its top with an `#error` that says to
  include it in the C file that defines `WOLLIX_IMPLEMENTATION`.
- **`wlx_get_interaction_for` is no longer documented.** It is the
  disabled-aware interaction query the built-in widgets use internally,
  and like them it exists only in the file that defines
  `WOLLIX_IMPLEMENTATION`. Code there that calls it still compiles;
  elsewhere, a custom widget calls `wlx_get_interaction`.
- **A CONTENT slot holds its content: rounded up, padding and minimum
  included.** A measured CONTENT size, of a linear slot or a grid row or
  column, is now rounded up to the device-pixel grid, so CONTENT slots
  can grow by up to one device pixel where a measure had a fraction.
  Before, a 36.25 px label got a 36 px column and wrapped its last letter
  onto a clipped second line. A widget also offers its slot padding and
  its minimum to a CONTENT track: a label with `.padding = 8` gets its
  text width plus 16 px, a button's `min_width` holds in a CONTENT column,
  and a widget with `.height = 30` and `.padding = 8` gets a 46 px slot
  instead of being squeezed to 14 px. A widget in a fixed or flexible
  slot offers no padding, so this does not change scroll panel heights.
- **A grid with a flexible row as an auto-height scroll panel's body takes
  its content's height.** It filled the panel's viewport before, only
  because its rows' total held the height the panel started with (see the
  grid fix under Fixed). A linear body already takes its content's
  height.
- **A widget in a fixed slot of a vertical layout counts the whole slot.**
  A widget or scroll panel in one `PX` slot of a vertical layout now adds
  the slot's height to the layout's content height, whatever its own
  height, as a nested layout already did (see the fix under Fixed). Where
  that layout is an auto-height scroll panel's body, or sits in one, a
  widget shorter than its slot now lets the panel scroll to the slot's
  end. A widget over several slots, or in a slot of any other kind,
  counts its own height as before.
- **The web host measures a line's caret positions in linear time.**
  - It used to measure each unit of a run on the whole prefix so far, so
    the time grew with the square of the line's length. A page-sized move
    through a long document (Page Down, a jump) cost a frame of 80 to
    180 ms.
  - Now each face is classified once, when the host starts, by whether
    its glyph widths add up.
  - A face whose widths add up (no kerning, no width-changing ligatures)
    is answered by summing unit widths, each measured once per face and
    size.
    - An all-ASCII run takes the sum as it is.
    - A run with any other text is also measured whole once. Where the
      two differ, the run is measured prefix by prefix, as before. That
      happens where a glyph's width depends on its neighbours: CJK
      punctuation from a fallback face, Devanagari, Arabic, Hangul jamo.
  - Any other face is answered by measuring each word as it grows, adding
    the space at each space, and restarting a word every 32 units between
    two ASCII units.
  - Caret positions are unchanged: they match the old answer within
    0.01 px in Chrome and Firefox, CJK punctuation, Hindi, Arabic and
    jamo included. The dashboard's editor and the gallery draw pixel for
    pixel as before.
  - On a 10 MiB log in the default face, a page-sized move spends a
    median of 7 ms measuring, down from 40 to 50 ms (the measurement
    cache below included). A face whose widths add up takes about 1 ms a
    page. Japanese prose with punctuation still takes about 20 ms a
    page, in either face.
  - `ctx.font` is now assigned only when it changes.
- **The web adapter caches text measurements.**
  - A whole-string measure that was taken before, in the same font, size
    and spacing, is answered in `wollix_wasm.h` without a call into the
    host, as the Raylib and SDL3 adapters already do.
  - On a 10 MiB log in a read-only editor, an unchanged frame went from
    77 measuring calls to none.
  - A full table evicts the entry used longest ago, so the strings a
    frame repeats stay cached after a long document has been paged
    through.
  - `WLX_WASM_TEXT_CACHE_CAP` (default 2048; 0 compiles the cache out),
    `WLX_WASM_TEXT_CACHE_PROBE_LIMIT` and `wlx_wasm_text_cache_clear()`
    mirror the Raylib knobs. The cache costs about 160 KiB of linear
    memory and no module size.
- **The published demo pages can be found and previewed.** The dashboard
  and the gallery on GitHub Pages carry a description, a canonical
  address and link-preview tags that show the README screenshots, and
  each canvas holds a short text about Wollix for search engines and
  screen readers. With JavaScript on, nothing on the pages looks
  different; with it off, each page says what Wollix is and links to the
  repository. The site gains a `sitemap.xml`. `make docs-check` holds the
  two pages to the same tagline and sentence as the README. The page text
  also says that the same C code runs natively through Raylib or SDL3 and
  in the browser through WebAssembly, and that Wollix can be called from
  C++. Each page carries schema.org `SoftwareSourceCode` data that names
  the GitHub repository, so search engines can tell the demo pages
  belong to a C library rather than a web one.
- **The gallery's Overview describes Wollix in the identity's words**: a
  header-only, immediate-mode UI toolkit for C11 that includes a text
  editor, with backends for Raylib, SDL3 and the web. It called Wollix a
  GUI library.

### Fixed

- **A NULL context stops at the frame entry in every build.**
  - The bug: on wasm32, address 0 is ordinary linear memory, so a NULL
    context did not fault. `wlx_begin` wrote the frame's state over the
    module's static data, and the frame died later at an unrelated check
    with a garbled message. Native builds fault at the first read.
  - Now: `wlx_begin`, `wlx_context_init_raylib`, `wlx_context_init_sdl3`
    and `wlx_context_init_wasm` abort on a NULL context in every build,
    before any write, with a message that names the call. Other entries
    keep no check: every call in a frame follows `wlx_begin`.
- **Typing in the SDL3 demos keeps up when the GPU is busy.**
  - The bug: the SDL3 dashboard, gallery and `demos/sdl3_demo.c` asked for
    8x multisampling, twice what the Raylib demos ask for. Typing redraws
    the window several times a key. On an integrated GPU shared with
    another busy application, an 8x window fell behind: on the dashboard's
    maximized Editor page, a key took a median 72 ms to reach the screen,
    against 44 ms at 4x.
  - Now: the SDL3 demos ask for 4x multisampling, as the Raylib demos do.
    On a quiet GPU a key takes about 20 ms instead of 25.
- **A text field's label no longer runs under the field box.** The
  inputbox and the editor keep at least three times `font_size` for their
  input. When the field was too narrow for the label and that minimum,
  the label was drawn at its full width first, and the box was drawn
  over its tail; with a transparent box, the label's tail and the text
  overlapped. The label is now drawn into the width left to it: it stops
  at the box, or, in a multiline inputbox with `wrap`, it wraps into rows
  over the field's height. A label that fits is drawn as before.
- **An empty dropdown no longer stays open.** A face click on a dropdown
  with no options opened it with nothing to show. An outside press did
  not close it (only Escape or another face click did), and when options
  arrived later the list appeared without a click. A dropdown with no
  options now stays closed.
- **A slider's label follows `content_align`.** The label was always
  drawn vertically centred and left-aligned, whatever `content_align`
  said. In a slider taller than its font, top and bottom alignment now
  move the label.
- **Editor colour spans line up with the caret on a kerning backend when
  the line is measured.** With no stored geometry for a line (a
  `span_color` editor's first frame, or a line outside the retained
  window), the editor placed each colour span at the sum of the spans
  before it. On a backend that kerns (SDL3, the web), that drifted from
  the caret and the selection by the kerning at each span edge: in
  "AV|X", the X drew a pixel right of the caret after the V. Spans are
  now placed by the same prefix measure the caret uses.
- **A string measured in many text styles stays in the Raylib
  measurement cache.** Every style of one string started its lookup at
  the same slot, and a lookup reads only eight. A string in more than
  eight styles kept evicting its own entries: N styles were measured
  again N - 7 times every frame. The core does this every frame by
  measuring a space in each text style it lays out, so a page with ten
  styles re-measured three spaces a frame. The style now offsets where
  the lookup starts. A string in a single style starts where it did.
- **The web adapter's measure ignores NULL size outputs.** It wrote the
  host's measurement through them, which in a browser lands at address 0
  of linear memory. It now measures nothing, as the Raylib and SDL3
  adapters do; NULL text still measures as the empty string.
- **A paste on Raylib is capped like one on SDL3 and the web.** The
  Raylib adapter handed the core Raylib's clipboard string as it was; it
  is now copied under `WLX_RAYLIB_CLIPBOARD_MAX` (16 MiB by default, the
  cap the copy direction already had), cut at a UTF-8 boundary.
- **SDL3 shows the text cursor again after an SDL re-init.** The adapter
  kept the system cursors it created for the life of the process, but
  `SDL_Quit` destroys every cursor, so after an `SDL_Quit` / `SDL_Init`
  cycle and `wlx_context_init_sdl3` the I-beam never showed again. The
  cursors and the mouse buttons' previous state now belong to the window
  state that a re-bind resets, and `wlx_context_init_sdl3` drops the
  retained text of the renderer before, as the Raylib and web inits clear
  their caches.
- **The caret at a soft wrap is drawn on the row it was sent to.** At a
  wrap break the end of one row and the start of the next are the same
  text offset, and the textarea and the editor drew it on opposite rows.
  - **Textarea:** a caret at column 0 could not move DOWN past a wrapped
    line (it stayed drawn at the end of the row above). HOME on a
    continuation row and a click at its left edge also landed on the row
    above.
  - **Editor:** a click past a row's last glyph landed at the start of
    the next row.
  - **The fix:** both now follow one rule. A break belongs to the row it
    starts, and a row's last caret position is one text unit before its
    break, where END, a click past the row's end, and an UP/DOWN past a
    shorter row's end land.
- **A widget given a NULL required pointer keeps its slot.** `wlx_inputbox`,
  `wlx_textarea`, `wlx_slider`, `wlx_toggle`, `wlx_radio`, `wlx_dropdown`
  and `wlx_menu_button_begin` reported the NULL and returned before
  taking their slot, so every widget after it in the layout moved up one
  slot. `wlx_checkbox` accepted a NULL `checked` silently and stayed
  clickable. Each now reports, then draws itself disabled on a stand-in
  value (empty, off, unselected, closed) in its own slot, and returns
  `false`.
- **A label's `.style` sizes it like its flat typography fields.** A
  label given its typography through `.style` drew in the style's font
  but measured and sized from the theme's: in a CONTENT row,
  `.style.font_size = 40` gave a 16 px row with the text overflowing it.
  The style's colour also skipped the label's `.opacity`, so a faded label
  kept full-strength text. `.style` now replaces `font`, `font_size`,
  `spacing` and `front_color` before anything resolves, so the minimum
  height, the CONTENT size, the image gap and the opacity all follow it.
- **The gradient and the corner radius reach every widget's background
  box.**
  - **Gradient:** `.gradient_top` / `.gradient_bottom` drew only on
    `wlx_widget` and containers, though every widget declares them. They
    now draw on label, button, the dropdown and menu-button faces,
    checkbox, inputbox, textarea, editor, progress and the scroll panel.
    A label draws its gradient without `show_background`.
  - **Corner radius:** `.corner_radius` now shapes the checkbox's box and
    the progress track.
  - **Light theme:** a disabled widget in a theme that brightens disabled
    colours (the built-in light theme) no longer draws an invisible shadow
    and glow from its unset colours.
- **The checkbox, toggle and radio share one frame.** They had drifted
  apart since the toggle and radio were copied from the checkbox.
  - **Wrapping:** with `.wrap`, a toggle or radio label wraps into the
    widget's content height, as a checkbox label did, instead of the
    height of one row.
  - **Small slots:** in a content rect shorter than the font, the toggle's
    track and the radio's ring shrink as the checkbox's box did, instead
    of overflowing.
  - **Hover:** `wlx_checkbox` gains `.hover_brightness` (unset is the
    theme's), as the other two have.
- **Including `wollix.h` twice in the implementation file compiles.**
  The public half had an include guard and the implementation did not, so
  a second include in the file that defines `WOLLIX_IMPLEMENTATION`
  redefined every function. The implementation now expands once per
  translation unit.
- **Split pairing mistakes report in every build.** A `wlx_split_next` or
  `wlx_split_end` with no split open, and a `wlx_split_end` whose second
  pane was never opened, reported only in `WLX_DEBUG` builds; a release
  build saw only the scroll-panel and layout reports the stray call
  caused, if any. The split's depth now lives in `WLX_Context` and the
  check runs in every build.
- **A debug build's once-per-site warnings stay once per site.** Once
  `WLX_DEBUG` had warned at 64 distinct sites, every further new site
  warned on every frame it was reached. One line now says further sites
  are suppressed, and they stay silent. The duplicate-id check, which
  stops tracking past 384 widget sites in a frame, now says when it
  stops. One warning carried a non-ASCII dash.
- **Menu and image misuse reports instead of aborting.** A `wlx_menu_end`
  with no menu open, a `wlx_menu_item` or `wlx_submenu_begin` outside a
  menu body, and a menu nested deeper than `WLX_MENU_STACK_MAX` aborted
  release builds. An unloaded `wlx_image` texture failed a plain `assert`
  in debug builds. Each now reports through the error surface and
  degrades: the end is ignored, the item is not drawn, the submenu or
  over-deep menu stays closed, and the image draws nothing in its slot.
  The `WLX_IMAGE_ASSERT_TEXTURE_VALID` override macro is gone; an error
  handler sees the report instead.
- **Rounded borders lie inside their rect on Raylib and on the web.**
  Raylib drew a rounded outline outside the widget's rect, and the web
  centred it on the rect's edge, so the same border sat up to its width
  further out than on SDL3, and a thick one overlapped its neighbours.
  Every backend now draws an outline inside its rect, sharp or rounded,
  keeping the corner's outer radius. A border too thick for its rect
  fills it, which on the web also stops a sharp one spilling out. On
  Raylib, a rounded border at least as thick as its corner radius has
  square corners. Raylib now builds a rounded border from corner rings
  and side rects on the fill's own corners, so it lands in the same place
  on Raylib 5.5 and on newer builds, and a 1 px one is no longer a line
  centred on the edge. A fill under an opaque border stops at the
  border's centre line (boxes, buttons, containers, and the toggle and
  slider tracks), so the fill no longer shows through the border's
  anti-aliased edge on the web. The `WLX_Backend` contract states the
  rule for custom backends.
- **The text and effect entries for custom widgets can be called from any
  source file.** `wlx_measure_text`, `wlx_measure_text_slice`,
  `wlx_draw_text`, `wlx_draw_text_slice`, `wlx_cmd_record_shadow`,
  `wlx_cmd_record_glow` and `wlx_cmd_record_gradient_v` were documented as
  public, but they existed only in the file that defines
  `WOLLIX_IMPLEMENTATION`. From any other source file a call did not
  compile under C99 rules, or did not link. They are now declared with
  the rest of the API and have external linkage.
- **Typing with a scrollbar thumb held keeps the view where the thumb put
  it.** In the textarea and the unwrapped editor, the frame a character
  was typed on scrolled back to the caret, and the next frame the held
  thumb pulled the view back, so the text jumped once per key. The
  editor's horizontal thumb did the same. The wrapped editor already held
  its view.
- **An editor follows its caret again after a drag-select that ended in a
  blur.** If Escape was pressed while a drag-select was scrolling past the
  editor's edge, with the button still held, the auto-scroll stayed marked
  as running after the release. From then on the editor did not scroll to
  its caret: after Tab and Ctrl+Home the caret was at the document start
  and out of view. A drag-select now stops its auto-scroll however it
  ends: on release, on a blur, or when a composition takes the pointer.
  The inputbox already recovered on its next focused frame.
- **A text field's scrollbar thumb takes a press only where the pointer
  belongs to it.** The thumbs of the inputbox and of the editor (both
  bars) tested only their own rect. A press on an overlay over a thumb,
  such as a dropdown list or a menu over a textarea, also dragged the
  field under it, and a thumb that a scroll panel had scrolled out of view
  still took presses at its hidden position. A press now needs the pointer
  over the thumb inside the clips of its containers, and the thumb's layer
  on top there, as a scroll panel's own thumb already did.
- **A debug build no longer warns about FLEX in a slot with a fixed
  height.** In an auto-height scroll panel, a `WLX_DEBUG` build warns when
  a layout's FLEX slots have no fixed height to divide. It also warned
  when that layout sat in an auto slot sized in pixels, or in a pixel row
  of a grid, where the height is fixed. Those are quiet now; a layout in a
  FLEX auto slot still warns.
- **A scroll panel in a CONTENT slot counts its slot padding.** The panel
  reported its height without the padding around it, so a CONTENT slot
  holding a 100 px panel with `.padding = 10` was 100 px: the panel's
  viewport was cut to 80 px and the next sibling overlapped it. The panel
  now reports as a widget does, padding included, on both axes (an
  explicit `.width` in a horizontal CONTENT slot offers its padding too).
- **A child in an auto layout's slot, or in a vertical FILL slot, counts
  the slot.**
  - A child in a pixel slot of a vertical layout already counted the
    slot's height toward the layout's content height. Children of auto
    layouts (`wlx_layout_begin_auto`) and of FILL slots counted their own
    height instead.
  - In an auto-height scroll panel, a label taller than its auto slot,
    beside a FLEX auto slot, then added its overflow every frame and the
    panel never rested.
  - Rows shorter than their auto or FILL slot left the content short, and
    the rows past the viewport could not be scrolled to: ten 20 px labels
    in 40 px auto slots reported 200 px of a 400 px list.
  - Every fixed slot now counts its height: pixel slots, vertical FILL
    slots (which take the visible height) and auto slots, whether sized by
    the layout or by `wlx_layout_auto_slot`. A PERCENT or FLEX auto slot
    still counts the child, since its size follows the layout's.
- **A vertical layout counts its gaps once, and a nested layout reports
  them.**
  - A layout added one gap per slot its children consumed, so a child over
    two slots added the gap inside its span a second time. In an
    auto-height scroll panel whose children report their slots, the
    content then grew by one gap every frame and the UI never rested. A
    layout now adds one gap between each two children it placed.
  - A nested layout reported its height to a CONTENT slot before adding
    its own gaps, so the slot came up short and the next sibling
    overlapped its last row (60 px for three 20 px rows 10 px apart). It
    now reports the whole height.
  - A nested layout over several pixel slots credited only the last of
    them; it now reports its own height over the span, as a widget over
    the same slots does.
- **An inputbox no longer reads or writes past a buffer that has no NUL
  inside `buffer_size`.**
  - The bug: the widget took the buffer's length with an unbounded
    `strlen`. A buffer filled to `buffer_size` with no terminator was read
    into the memory after it, and a Backspace or Delete then wrote there.
    Nothing was reported.
  - Now: the widget reads at most `buffer_size` bytes. A buffer with no
    NUL among them is reported as `WLX_ERR_BAD_ARGUMENT` and terminated at
    its last byte, and the edit stays inside it.
- **A segmented progress bar given NaN no longer runs into undefined
  behaviour.** NaN passed both of the value's clamps and reached a
  float-to-int conversion. NaN now counts as 0, an empty bar, which is
  what a continuous bar already drew.
- **`make test-asan` stops at undefined behaviour.** The sanitizer run
  printed a runtime error and went on to pass. It now halts there, so a
  defect of that kind fails the gate.
- **The web build's `calloc` and `malloc` return NULL for a size that
  would wrap.** The bare-WASM libc shim multiplied and added sizes
  unchecked, so a huge request from application code could hand back a
  block smaller than asked for. The core already bounds its own sizes.
- **SDL3 text no longer gets slower with every page an application
  shows.**
  - The bug: the SDL3 adapter found a retained text by walking its cache
    from the first entry. The cache fills in the order strings are first
    drawn, so the strings of a page opened later sat behind those of every
    page before it, and each text measure and draw read all of them.
  - On the dashboard's Editor page, opened after the Overview, a frame cost
    about 12 ms in the demo build, where Raylib took about 4 ms. After every
    other page had been visited it cost about 28 ms.
  - Now: the cache has a hashed index, and a lookup reads at most
    `WLX_SDL3_TEXT_CACHE_PROBE_LIMIT` slots (8, a new knob) at any fill.
    The same page costs 4.7 to 5.9 ms, whatever was shown before (3.1 to
    3.7 ms at `-O2`).
  - A miss whose eight slots are all in use evicts the entry used longest
    ago among them; before, it was the one used longest ago in the whole
    table.
  - `WLX_SDL3_TEXT_CACHE_CAP` (4096) entries now take 8192 slots, about
    1.1 MiB of static storage instead of about 610 KiB.
  - `WLX_Perf_SDL3_Frame` gains `text_cache_probe_steps`, the slots the
    lookups read.
- **The web canvas keeps its scale after a browser zoom.**
  - The bug: the host scaled the canvas drawing to the pixel ratio only
    when it resized the canvas. A zoom can change the ratio and the
    canvas's CSS size together and leave its pixel size as it was, as
    from 1280x800 at ratio 1 to 1024x640 at 1.25. Drawing then kept the
    old scale, and no longer matched the pointer or filled the canvas.
  - Now: the transform follows the ratio on every frame.
- **A grid with a flexible row no longer grows on every frame.** In a
  grid with a `PX` row and a `FLEX` row, a cell taller than the `PX` row
  made the grid report its overflow as content; inside a CONTENT slot or
  an auto-height scroll panel the grid grew by that much, the `FLEX` row
  took the growth, and the same happened on the next frame. Beside a
  flexible row a fixed row now counts at most its own height, the taller
  cell draws past its row, and a `WLX_DEBUG` build reports the row once.
  A `PX` row whose cells are shorter than it now counts its whole height
  as well, so the flexible row beside it gets all of its content instead
  of coming up short by the difference.
- **A grid sized by its own content no longer grows without bound or
  holds its height.** Earlier releases have this too, back to v0.3.0 at
  least.
  - Which grids: one in a CONTENT slot or row, one that is an auto-height
    scroll panel's body, or one inside a layout sized that way.
  - It reported the larger of its rows' content and their resolved total.
    Percentage, `FILL`, `FLEX` and `AUTO` rows resolve from the grid's own
    height, so the total fed that height back.
  - Rows adding up to more than the grid (a `FILL` row beside another row,
    or percentages over 100 %) grew it on every frame. A flexible row held
    it at its largest, so it never shrank when its content did.
  - Such a grid now reports its rows' content alone. Rows that add up to
    more than the grid draw past it.
  - A `WLX_DEBUG` build reports them, and also rows that resolve past a
    grid's height in any slot.
  - `FILL` in a grid has always been a share of the grid, not of the
    viewport, and the docs now say so.
- **A vertical layout sized by its content keeps its fixed slots.**
  Earlier releases have this too, back to v0.3.0 at least.
  - The bug: a widget in a `PX` slot added its own height to the layout's
    content height, not the slot's. A layout in a CONTENT slot or an
    auto-height scroll panel is sized from that height.
  - A widget shorter than its slot (a 20 px label in a 25 px slot) left a
    `FLEX` slot beside it short by the difference, or, with nothing else
    to size the layout, drew the slot past the layout's end.
  - A widget taller than its slot, beside a widget that fills its `FLEX`
    slot, grew the layout by the overflow on every frame.
  - Now: the slot counts its own height, the `FLEX` slot gets its
    content, and a taller widget draws past its slot, as in a grid's
    pixel rows.
- **An auto-height scroll panel no longer rests with a stale scrollbar.**
  The panel draws its scrollbar from the content height the frame before
  measured. When the frame that measured a new height drew nothing new
  (a blank spacer added, rows culled below the viewport), a loop that
  waits rested before the scrollbar caught up, until the next input. The
  panel now asks for the next frame when its measured height changes.
- **A grid's CONTENT column or row applies its new size without input.**
  A grid lays out with its CONTENT tracks a frame late. When a widget's
  explicit `.width` or `.height` grew past its track, it was clamped to
  the old cell, the frame drew what the last one drew, and its neighbour
  kept its place until the next input. The grid now asks for the next
  frame when a track's measurement changes.
- **A tooltip waits out its delay when its anchor comes back.** A frame
  that skipped `wlx_tooltip_for` (another view shown for a while) left the
  hover running, so the first frame back added its whole frame time, in a
  loop that waits possibly many seconds, and the tip showed at once. A
  skipped frame now ends the hover as a pointer that leaves does.
- **An idle SDL3 application quits at once.** A loop written as the setup
  pattern showed polled the quit, drew one more frame and then called
  `wlx_sdl3_wait_frame`. That frame was unchanged and scheduled nothing,
  so the helper waited for an event and the window stayed open until the
  mouse moved or a key was pressed. The adapter now notes a quit or a
  window's close request as it is queued, and the next wait returns at
  once; the call that returns uses the note up, so a loop that cancels the
  quit waits normally after it. The pattern and `demos/sdl3_demo.c` skip
  the wait once the loop is ending. Under Emscripten the helper returns at
  once, as the Raylib helper does on the web.
- **The Raylib adapter's measurement cache no longer re-measures a frame's
  strings once it is full.**
  - When a lookup's 8-slot probe window was full, the miss evicted the
    slot its hash named, even an entry the current frame had just used.
  - After a session had measured more distinct strings than the table
    holds (other pages of an application, a long document paged
    through), the strings a frame repeats evicted one another on every
    frame.
  - Measured with the adapter's code: a 1,700-string frame (about the
    dashboard's Theme Lab) after 2,000 to 8,000 earlier strings
    re-measured 178 to 506 strings every frame. That cost about 1 ms of
    text measuring a frame at `-O2`, against 0.12 ms now.
  - A miss now evicts the entry used longest ago in its window, so it
    re-measures 0 to 2 strings.
  - The adapter counts frames for that order in its frame-time callback,
    which the core calls once per frame, so the order holds whatever
    input handler an application uses.
  - The SDL3 adapter's cache, a least-recently-used table, was not
    affected.

- **The CMake target links the C maths library.** `wollix::wollix` did not
  carry `libm`, so a program that linked the target alone failed on Linux
  with undefined `roundf`, `floorf`, `ceilf` and `fmodf`; one that also
  linked Raylib or SDL3 got the library from them and never noticed. The
  target now links `m` on every platform but Windows, where the C runtime
  holds these functions, and the installed package does the same.
- **The installed CMake package accepts 32-bit consumers.** Its version file
  declared it 64-bit only, so a 32-bit or wasm32 project, Emscripten's
  among them, could not use a prefix that a 64-bit build had installed. A
  header-only package suits every pointer size, and the version file now
  says so. A new CTest test, `cmake_consumer`, installs the package, builds
  a program against it with `wollix::wollix` alone and runs it, and reads
  the version file as a 32-bit consumer would.
- **The editor's text no longer moves sideways when a line is added or
  removed.** The line-number gutter is sized by the digit count of the
  line total, as documented, instead of by the total's own digits. Fonts
  that kern digit pairs, such as the web host's sans-serif with its
  tighter "11", made the gutter one or two pixels wider or narrower on an
  Enter from 30011 to 30012 lines, and every line shifted with it.
- **Ctrl+Home and Up scroll a wrapped editor back to its first line.** A
  document a fraction of a row taller than the editor kept its first row
  partly hidden after Ctrl+End: the caret on that row counted as visible
  because the row was the window's top row, so no key brought the top of
  the document back into view.
- **Drag-select scrolls at the speed the pointer's distance sets.**
  - The bug: a drag held past the edge of an editor or an inputbox moved
    the view a whole line, or a character, on every frame, whatever the
    distance. That was 60 lines a second on a 60 Hz display and 144 on a
    144 Hz one, and the view moved even when no time passed.
  - The cause: the caret-follow scrolled to show the caret's partly
    visible edge line on top of the auto-scroll. A drag past the bottom
    or right edge also placed the caret on the line just out of view.
  - Now: the view moves 15 px a second for each pixel past the edge (up
    to 60 px), in every direction, as documented. Affected were the
    editor (wrapped downward, unwrapped both ways), the multi-line
    inputbox, and the single-line inputbox sideways.
- **An editor shorter than one line no longer jumps on every caret move.**
  With the band a few pixels shorter than a line, caret-follow
  alternated between showing the top and the bottom of the caret's line.
  The text moved 2 px on every keystroke and arrow key. It now shows the
  line's top and stays there.

## [0.10.0] - 2026-11-18

The idle release: an untouched application stops drawing.
`wlx_frame_delay` says when the next frame is needed, and one call per
backend lets the loop rest until then, on Raylib, SDL3 and the web. Grid
columns can size to their content, and text costs less to draw, most of
all on Raylib. The names deprecated through 0.9 are removed, each with a
direct replacement (see Changed (Breaking)); they are the only public
names this release takes away, and no public signature changes. Two statements
about the project change as well. Wollix now describes itself as a UI
toolkit: "Woven UI for C.". And the 0.9.0 promise that the API would stop
changing is withdrawn until a release announced as the 1.0 candidate
freezes it. Until then a minor release can break the API, with a
migration.

### Changed (Breaking) - the names deprecated through v0.9 are removed

- **The names deprecated through v0.9 are gone,** as the 0.9.0 notes said
  they would be in the first minor release after it. Code that still uses
  one no longer compiles; each has a direct replacement.
  - `.align` on text and image options: use `.content_align`.
  - `.widget_align`: use `.slot_align`.
  - `.padding` on `wlx_tooltip_for`: use `.content_padding`.
  - `WLX_FLOAT_UNSET`: use `WLX_UNSET`. A brightness at or below `-1`
    still reads as unset; only the name is gone.
  - `WLX_Backend_V1` and `wlx_backend_from_v1`: write a v2 table. Append
    `void *user` to every callback and set
    `.contract_version = WLX_BACKEND_CONTRACT_VERSION`.
  - `WLX_BACKGROUND_COLOR`, `WLX_SCROLLBAR_COLOR` and
    `WLX_HOVER_BRIGHTNESS`: use `ctx->theme->background`,
    `ctx->theme->scrollbar.bar` and `ctx->theme->hover_brightness`. The
    theme's values differ from the constants' (the dark theme: 27, 50
    and 0.08, against 18, 38 and 0.75).

  `WLX_PADDING_USE_THEME` and `WLX_SCROLL_AUTO_HEIGHT` are not part of
  this: they are request tokens, documented in SENTINEL.md, and stay.

### Added

- **Frames on demand: an untouched application stops drawing.** A Wollix
  loop drew every frame at the display rate, which kept a processor core
  busy while nothing changed. `wlx_frame_delay(ctx)`, read after
  `wlx_end`, now says when the next frame is needed: `0` for now, a
  positive number of seconds, or negative (`WLX_UNSET`) when nothing is
  scheduled and only input needs a frame. Three things set it, and the
  earliest wins: input that differs from the previous frame's or carries
  an event; a frame whose backend draw calls differ from the previous
  frame's, which asks for one more, so hover, popups and CONTENT slots
  settle by themselves; and requests, `wlx_request_frame(ctx)` for now
  and `wlx_request_frame_after(ctx, seconds)` for later. The core asks
  for its own timers through the same two calls: the caret's next blink
  edge, the rest of a tooltip's delay, the next frame of a drag that
  scrolls a text widget while the view can still move. A clock that a
  frame starts or resets (the caret's blink, a tooltip's hover) takes none
  of that frame's time, since the frame that ends a rest has the whole
  rest as its frame time; a delay that never comes due (infinity) is no
  request. The value is advice: the core never waits,
  blocks or skips the application's code, and an application that reads
  nothing behaves exactly as before, its frame time included. Nothing is
  added to `WLX_Backend` or `WLX_Input_State`, and the contract version
  stays 2. Under `wlx_begin_immediate` the value is always `0`. The
  comparison is one 64-bit fold per draw call with no allocation;
  `make perf-test` and `make perf-editor` pass with no pin amended.
- **What an application and a custom widget must do.** The comparison
  sees what Wollix sent to the backend. Pixels that change behind an
  unchanged texture handle, anything the application draws itself, and
  data that will change the next frame (an animation's next step, a timer
  of the application's own, a reply from the network) need a request, on
  every frame they are pending: `wlx_begin` clears the requests of the
  frame before. A number that changes on every frame, a frame-rate label
  for instance, keeps the loop drawing; sample it instead. LAYOUT_MODEL
  ("Frames on demand") and WIDGETS ("Timers in a custom widget") have the
  rules, and the new `demos/frame_request.c` is the running example.
- **`wlx_sdl3_wait_frame(ctx)`**, called after `SDL_RenderPresent`. It
  returns at once when a frame is due, waits for an event when nothing is
  scheduled, and otherwise waits for an event no longer than the delay.
  The event that ends the wait stays in the queue for the application's
  own `SDL_PollEvent` loop.
- **`wlx_raylib_wait_frame(ctx)`**, called after `EndDrawing`. With
  nothing scheduled it blocks in one poll under Raylib's event waiting.
  With a delay pending it sleeps in slices of at most 1/60 s and polls
  after each. A Raylib poll erases what the poll before it brought, so
  the helper looks after every poll and returns at the first sign of
  input: mouse motion, the wheel, every mouse button and keyboard key,
  typed characters, a close request, a resize, a focus change, a scale
  change. Characters it takes from Raylib's queue reach the next frame
  through `wlx_process_raylib_input`. From its first call on the adapter
  reports frame time from its own clock, the wait included, also in an
  iteration that skips the helper; a loop that never calls it gets
  `GetFrameTime` as before. The blocking wait needs Raylib's desktop GLFW
  platform; on 5.5's other platforms it returns after one poll. Its limits: a
  pending delay costs about 5 % of one core, because Raylib's `WaitTime`
  spins; a timed wait cannot see the window being uncovered; an
  application that reads `GetCharPressed` itself does not see the
  characters the helper took; it replaces `EnableEventWaiting`; gamepads
  and gestures are not watched. It uses only functions `raylib.h`
  declares. `make test-raylib`, new and in CI, runs the adapter's input
  path against a stand-in for Raylib's poll, with no window.
- **`wlx_wasm_schedule_frame(ctx)` and a host that schedules.** Called
  after `wlx_end` in the frame export, it passes the delay to the host
  through the new `schedule_frame` import. `web/wollix_wasm.js` then runs
  the next frame at once, after the delay, or only when something wakes
  the loop: pointer, wheel, keyboard, composition and clipboard events,
  window focus, a resized canvas, a changed pixel ratio, a page shown
  again. Called outside the frame export, after a request made between
  frames, it acts at once and can only bring a frame sooner. After a
  scheduled wait the frame time is the real time that passed, a hidden
  tab included; the 0.25 s clamp now protects only a page that draws
  every frame. A frame that throws still schedules the next. A module that
  never calls it does not import `schedule_frame` and gets a frame on
  every animation tick, as before. Two query parameters help diagnosis:
  `?wlx_continuous=1` forces the continuous loop and `?wlx_frame_stats=1`
  exposes a frame counter. The host also provides `perf_now_ns`, the
  clock a module built with `WLX_WASM_PERF_TIMESTAMP` imports.
- **`WLX_FRAME_CHECK`**, a compile-time switch that finds a missed
  request. With it defined the helpers never wait, and the core reports,
  through `WLX_ERROR_PRINT` and once per place, a frame that drew
  something new although no input arrived and no request was due. The
  report names the first draw call that differs, with its kind and
  rectangle. It is independent of `WLX_DEBUG` and `WLX_PERF`.
- **`demos/frame_request.c`**: a progress bar that asks for every frame
  while it runs and a clock that asks for one frame a second, in a loop
  that otherwise rests.
- **Measured** on the development machine, back to back, as percent of
  one core. Raylib dashboard untouched: 89.6 % to 0.0 %, no frames drawn;
  with the editor's caret blinking: 65.1 % at 60 frames a second to 9.1 %
  at 4. Raylib gallery untouched: 32.6 % to 0.0 %. `demos/sdl3_demo`:
  29 % to 0.0 %; the SDL3 dashboard and gallery draw no frames untouched.
  Web dashboard and gallery: 60 frames a second to none, and 4 a second
  with the editor's text focused. The Raylib readings were taken against
  an unoptimised Raylib build, which makes each drawn frame dearer; the
  0.0 % rests do not depend on it.
- **Grid columns that fit their content.** `WLX_SLOT_CONTENT` and its
  `_MIN`, `_MAX` and `_MINMAX` forms now work in the `col_sizes` of
  `wlx_grid_begin` and `wlx_grid_begin_auto`. A CONTENT column takes the
  widest width its cells offer and uses it on the next frame.
  - A cell offers its widget's explicit `.width`, else the widget's
    intrinsic width: the same single-line measure a CONTENT slot of a
    horizontal layout uses. The cell's own width is never offered.
  - Widgets that fill their slot (slider, inputbox, editor and the like)
    and nested layouts offer no width. A column that holds only those
    takes its minimum.
  - In `wlx_grid_begin_auto` the column takes the widest cell among the
    rows laid out in the frame. `wlx_grid_begin_auto_tile` does not
    measure CONTENT columns, since its column count comes from the width.
  - A grid with a CONTENT column may have at most
    `WLX_CONTENT_SLOTS_MAX` (32) columns. Past that it is reported as
    `WLX_ERR_LIMIT` and its CONTENT columns take their minimum.
  - A grid may have CONTENT rows and CONTENT columns together.
  - A grid without a CONTENT column measures nothing new and keeps no
    extra state.

### Changed

- **The dashboard and the gallery rest when untouched**, on Raylib, SDL3
  and the web, as do `demos/editor`, `demos/input` and `demos/sdl3_demo`:
  each calls its adapter's helper. Both showcases now show the cost of a
  frame in milliseconds where they showed a frame rate, sampled a few
  times a second, since a rate says little once frames are drawn on
  demand and a number that changes on every frame would keep the loop
  drawing. The dashboard's pulsing status dot is steady
  (`dashboard_pulse_alpha` is gone from the demo's components header),
  and the packaged web dashboard is built with `WLX_WASM_PERF_TIMESTAMP`
  so its frame cost is real. `demos/editor` shows "-- fps" while it
  rests; F2 asks for every frame and shows the rate. The README's two
  screenshots are retaken.
- **Until the API is frozen for 1.0, a minor release can break it, with
  a migration.** The 0.9.0 notes said that from the next minor on,
  existing names, defaults and signatures keep working. That promise is
  withdrawn until a release announced as the 1.0 candidate freezes the
  API again. Until then a minor release can change a name, default or
  signature, or the backend contract, and lists each such change under
  `Changed (Breaking)` with its migration. A patch release does not break
  anything. The promise was made before anyone outside the project had
  used the API, so it protected no one while ruling out changes the
  design may still need. It replaces the single exception that README.md
  and CONTRIBUTING.md stated from 2026-11-13. Both files now say the
  same as this entry.
- **Wollix describes itself as a UI toolkit.** The tagline is "Woven UI
  for C.", and the description reads: a header-only, immediate-mode UI
  toolkit for C11 that includes a text editor, with backends for Raylib,
  SDL3 and the web. They replace "Woven layouts for C." and the
  description as a layout library: layouts are how Wollix places things,
  not all it is. No code changes with it. The README, the `wollix.h`
  header comment, the API reference and the vcpkg port's description use
  the same words, and `make docs-check` has a new check, `identity`, that
  fails when they drift apart.
- **A single line of fitted text opens a scissor only when it is too
  wide.** A label, button caption or other single line whose box hung
  past its rect only vertically got a scissor that the core then widened
  to the line's full height, so it clipped nothing. It no longer opens
  one. Each scissor change flushes Raylib's render batch, and the
  dashboard drew 17 of these per frame: with an optimised Raylib build,
  its frame falls from 6.5 to 4.9 ms of CPU, and its scissor calls from
  104 to 53. Multi-line text
  and lines wider than their rect clip as before. The one visible
  difference: glyph ink that reaches past its advance at the rect's left
  or right edge is no longer cut there.
- **The Raylib adapter looks each glyph up once, through a per-font
  table.** Raylib's `DrawTextEx` finds every glyph it draws twice, and
  each find is a linear search over the font's glyphs.
  `wlx_raylib_draw_text` and `wlx_raylib_draw_text_slice` now place the
  glyphs themselves, with `DrawTextEx`'s own arithmetic, and read each
  glyph index from a table keyed by codepoint.
  - The dashboard's frame ran 1,234 searches of about 62 steps each. It
    now runs none once the tables are filled, and draws the same pixels.
  - Its text draws take about half the time they did, with an optimised
    Raylib build or an unoptimised one.
  - `wlx_raylib_measure_text_advances` reads the same tables.
  - Text that contains a line break still goes to `DrawTextEx`.
  - Two new knobs size the tables: `WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS`
    (default 512) and `WLX_RAYLIB_GLYPH_TABLE_FONTS` (default 8). Either
    at `0` compiles them out. They take 16 KB of static memory at the
    defaults.
  - Every table entry is checked against its font when it is read, so a
    font reloaded at the same address never draws a stale glyph.
    `wlx_raylib_text_cache_clear()` releases the tables as well.
- **CONTENT in a grid's `col_sizes` is measured.** It used to resolve to
  0 px, or to its minimum. A grid that passed it anyway now gets a
  column as wide as its content (see Added).
- **A grid cell that spans several rows no longer sizes a CONTENT row,
  or the grid.** The same holds for a cell that spans several columns and
  a CONTENT column. Only one-track cells size a track.
  - Before, a row-spanning cell put its whole height on its first row. A
    cell with no explicit height takes the height of the rows it spans,
    so that first row grew by the others on every frame, without limit.
    That no longer happens.
  - The height a grid reports to its parent had the same fault. A
    CONTENT slot or an auto-height scroll panel around the grid sizes to
    that height. Two 30 px rows with a row-spanning label reported 80 px,
    and with default rows the grid grew on every frame. A grid now
    reports the larger of its row total and the sum of its tallest
    one-row cells.
  - A spanning cell whose content is larger than the tracks under it now
    overflows or clips by its own options, and no longer makes the grid
    taller. Give one of the spanned tracks `WLX_SLOT_CONTENT_MIN` or a
    fixed size to make room.
  - A grid whose every cell spans rows reports its rows alone. When a
    parent sizes to such a grid, give its rows a size.
  - Grids without a row-spanning cell are unchanged.

### Removed

- **`demos/auth.c`**, the login-card demo, with its `make auth` target
  and its CMake target. Its font stays: `demos/font_demo.c` uses it.

## [0.9.0] - 2026-11-08

The text release and the last breaking window: undo and redo in the
inputbox, textarea and editor, word-boundary wrap, grapheme-cluster
editing, composition input on SDL3 and the web, and a per-span colour
hook for syntax highlighting in the editor. One coordinated group
settles the option sentinels, the alignment names and backend contract
v2, so this is the final release that changes an option field's meaning
or the shape of the backend contract. Wollix now builds and runs its
tests on macOS and Windows as well as Linux, can be called from C++ and
consumed through CMake, reports contract errors in every build, bounds
its widget state, and maps logical units to device pixels on scaled
displays.

### Changed (Breaking) - v0.9 coordinated API group

One release, one group, and the last one. **v0.9 is the final release
that changes the meaning of an existing option field or the shape of the
backend contract**; from the next minor on, existing names, defaults and
signatures keep working. Renamed fields, constants and types keep a
deprecated alias of the same storage or value for **one minor version
after 0.9**, so existing code compiles unchanged; the aliases themselves
(`.align`, `.widget_align`, tooltip `.padding`, `WLX_FLOAT_UNSET`,
`WLX_Backend_V1`, `wlx_backend_from_v1`) are removed in the first minor
release after 0.9, exactly as the v0.6 aliases were removed in 0.7, and so
are the three pre-theme constants deprecated since v0.1.0
(`WLX_BACKGROUND_COLOR`, `WLX_SCROLLBAR_COLOR`, `WLX_HOVER_BRIGHTNESS`; use
`ctx->theme->background`, `scrollbar.bar` and `hover_brightness`, whose
values differ). Default
*meanings* cannot be aliased: each one below names its migration.

- **Backend contract v2: every callback carries an instance pointer.**
  Every `WLX_Backend` callback (the 22 of v0.8 and the two added below, 24
  in all) takes a trailing `void *user`, the table's new
  `user` member, passed by the core on every call and never read by it, so
  an adapter can reach per-instance state instead of file-scope globals
  (the in-tree adapters still use their globals this release and pass
  `NULL`). The table also carries `contract_version`, which must be
  `WLX_BACKEND_CONTRACT_VERSION` (`2`): `wlx_begin` checks it in every
  build, because a v0.8 table compiles with warnings on compilers older
  than GCC 14 and calling it through the v2 signatures is memory-unsafe.
  Migration, one line: `ctx->backend = wlx_backend_from_v1(&my_table);`
  with the v0.8 table typed `WLX_Backend_V1` (the shim and the type are
  removed in the first minor after 0.9); or, for good, append `void *user`
  to each callback and set `.contract_version`. An application that
  overrides individual callbacks of an adapter-installed table forwards
  `user` unchanged and never repoints `backend.user`. The v2 table gains
  two optional members this release: `float (*get_content_scale)(void
  *user)` (device pixels per unit; NULL or a zero-initialised table means
  1.0) and, last, `void (*set_text_input_area)(const WLX_Text_Input_Area
  *area, void *user)` (the composition anchor, below; NULL never tells
  the platform); the shim leaves both NULL. The version stays `2`, and
  this shape, members included, is the one that freezes after 0.9.
- **`WLX_Input_State` grows for composition input, and text input is
  focus-gated on SDL3.** `text_input` grows from 32 to 128 bytes
  (`WLX_INPUT_TEXT_BYTES`), so a committed CJK clause is no longer cut at
  ~10 characters, and three fields are appended: `preedit[128]`
  (`WLX_INPUT_PREEDIT_BYTES`), the input method's current composition
  string as *state* (the whole string, replaced by each update, empty when
  none is in flight), with `preedit_cursor` and `preedit_sel_len` in
  codepoints (-1 unknown). Every offset after `text_input` moves; a
  recompile is the whole migration for C callers, and the WASM host's
  `INPUT_OFFSETS` table and `wollix_wasm.h`'s asserts moved together
  (`keys_repeated` 272, `modifiers` 336, `wheel_delta_x` 340,
  `mouse_right_down` 344, `preedit` 348, cursor 476, clause 480, size
  484). Both capacities are fixed constants, not configuration macros.
  On SDL3 the adapter no longer calls `SDL_StartTextInput` at init: text
  input starts when an editable text widget takes focus and stops when
  focus leaves (through the composition anchor), so the input method and
  any on-screen keyboard follow the focused field. An application that
  read `ctx->input.text_input` on SDL3 with no field focused stops
  receiving it; key codes are unaffected.
- **`.align` is `.content_align`; `.widget_align` is `.slot_align`.** The
  two alignment fields never said what they aligned: `content_align`
  places the text or image inside the widget rect (the typography field,
  and `wlx_image`'s), `slot_align` places the widget rect inside its layout
  slot, pairing with `padding` / `content_padding`. Both old names still
  compile via anonymous-union aliases of the same storage; every demo,
  test and doc is on the new names. Migration: rename the initializers
  (`sed -E 's/\.widget_align\b/.slot_align/g; s/\.align\b/.content_align/g'`
  over your sources does it; `title_align` is untouched).
- **`WLX_UNSET` is the single unset sentinel for numeric option fields.**
  Every option field follows one of two rules, documented in SENTINEL.md:
  zero is unset only where zero can never be a meaningful value (colors,
  fonts, `font_size`, ...); everywhere zero is meaningful the macro installs
  `WLX_UNSET` (`-1`) and the resolver replaces it with the theme, parent or
  widget default. `-1` was already the value on most fields, so
  `.width = -1` and friends keep working; `WLX_FLOAT_UNSET` (`-1e30f`) stays
  as a deprecated alias that still resolves as unset. The brightness shifts
  (`hover_brightness`, `thumb_hover_brightness`, `scrollbar_hover_brightness`,
  theme `disabled_brightness`) join the same sentinel: their domain is now
  `-1 < b <= 1`, and an explicit `-1.0f` means unset rather than a full
  black shift. Four fields have no usable literal zero and read `0` as
  unset as well: `rounded_segments` (the theme's count), the scroll
  panel's `wheel_scroll_speed` (20 px a notch) and its `roundness` /
  `rounded_segments` (ignored: the fill is square). Migration: write
  `-0.999f` for a full darken; spell the sentinel `WLX_UNSET`.
- **Panel roundness inherits the theme.** `wlx_panel_begin` `.roundness` and
  `.rounded_segments` were literal zeros while `.border_width` inherited
  the theme (v0.6); all three now inherit like every widget's. The bundled
  themes ship `roundness = 0`, so stock rendering is unchanged. Migration:
  under a custom theme with non-zero roundness, a panel that relied on the
  literal default passes `.roundness = 0`.
- **Tooltip `.padding` is `.content_padding`.** `padding` is the slot inset
  everywhere else and the tooltip's was an inner inset; the tooltip now
  carries the shared `content_padding` field group (per-side fields
  included) with its 6 px default. `.padding` still compiles via the
  deprecated alias. Migration: rename the initializer.
- **Menu `.width` follows the unset rule.** Unset resolves to 180 as before;
  an explicit `.width = 0` is now a zero-width list instead of 180, as `0`
  is on every other `width`. Migration: drop an explicit `0`.
- **A widget `.width` / `.height` of `0` is a zero size.** The sizing group
  is Rule U on paper, but every reader took `0` as unset, so an explicit
  `0`, or a computed size that reached `0` (a fill bar at 0%), filled the
  whole slot. `WLX_UNSET` is still the slot's size; `0` is now zero wide or
  zero tall: at the widget rect, in a CONTENT slot's measurement (no
  intrinsic text width), for the scroll panel, and for a submenu's
  `.width`. A text field (inputbox, editor) with `.height = 0` takes its
  one-line minimum, as any smaller height does. Migration: drop an
  explicit `0` that meant "fill"; check sizes computed from a fraction.
- **Panel `.title_align = WLX_ALIGN_NONE` is honoured.** The centred default
  moved into the macro; an explicit `WLX_ALIGN_NONE` now places the title
  at the raw rect origin instead of being resolved to `WLX_CENTER`.
  Migration: write `WLX_CENTER` if `WLX_ALIGN_NONE` was meant as "default".
- **Split sizes `WLX_SLOT_AUTO` are honoured.** `first_size`, `second_size`
  and `fill_size` default in the macro (`WLX_SLOT_PX(280)`, `WLX_SLOT_FLEX(1)`,
  `WLX_SLOT_FLEX(1)`); an explicit `WLX_SLOT_AUTO` reaches the layout as
  AUTO instead of being mistaken for the default. `wlx_slot_size_is_zero`
  is removed. Migration: none unless `WLX_SLOT_AUTO` was written to mean
  "default". On gcc, overriding one of them now trips
  `-Woverride-init-side-effects`, which is on by default, so a `-Werror`
  build fails where v0.8.0 was clean: add `-Wno-override-init-side-effects`
  beside `-Wno-override-init` (the CMake target carries both).
- **Compound content padding: unset means the widget default.** Writing
  `.content_padding = WLX_UNSET` on the inputbox, editor, split or panel now
  resolves to the widget's own inset (10, 10, 4, 2) exactly like omission,
  as SENTINEL.md always said, instead of `0` (the tooltip's already
  resolved to its 6); the constants are `WLX_INPUTBOX_CONTENT_PADDING`,
  `WLX_SPLIT_CONTENT_PADDING`, `WLX_PANEL_CONTENT_PADDING`. Omission is
  unchanged. Migration: write `0` for no inset (step 10).
- **Split `.gap` is a literal `0`** like every other container gap (its `-1`
  resolved to `0` and inherited nothing). Omission is unchanged.
- **`WLX_Id` is the widget id type, 64-bit on every target.** `WLX_State.id`,
  `WLX_Interaction.id`, `wlx_focused_id` and `wlx_push_id` carry `WLX_Id`
  (`uint64_t`) instead of `size_t`; on wasm32 ids widen from 32 to 64 bits.
  Callers that pass a `size_t` compile unchanged; one that stores an id in a
  `size_t` compiles too, but truncates on wasm32 (step 11); an id printed
  with `%zu` needs `PRIu64`. Every id value changes with the derivation fix under
  Fixed (ids were never stable across builds, since the call site is part of
  the hash).
- **Persistent widget state has a lifetime.** `wlx_get_state` data, and
  the state every stateful widget keeps, no longer survives until the
  program exits. State survives while its id is requested at least once
  every `WLX_STATE_MIN_AGE` frames (300); unrequested longer, it may be
  reclaimed at `wlx_begin` once the context holds more than
  `WLX_STATE_EVICT_THRESHOLD` entries (4096), or by `wlx_state_prune`, and
  comes back zeroed. Below the threshold nothing is ever reclaimed, so an
  application whose live set stays under it sees no change. Reclaimed
  blocks are recycled by size (bare-WASM builds, whose `free` is a no-op,
  reclaim too); an editor's line index and a widget's undo journal go with
  their state entry, and so does the `WLX_DEBUG` content-slot oscillation
  record, which follows the layout's id: a recycled block brings no bounce
  history to the layout that receives it. Migration: state that owns resources, or must outlive
  long absences under pressure, defines `WLX_STATE_EVICT_THRESHOLD` as
  `0`; `WLX_State.data` is valid through the frame that returned it, so a
  pointer kept across frames is outside the contract (under an address
  sanitizer recycling is off and such a use is reported).
- **The `_auto` begins, the slot-style entries and the list clipper record a
  call site.** `wlx_layout_begin_auto_impl`, `wlx_grid_begin_auto_impl`,
  `wlx_grid_begin_auto_tile_impl`, `wlx_grid_cell_impl`,
  `wlx_slot_style_impl`, `wlx_grid_cell_style_impl` and
  `wlx_list_clipper_begin_impl` take a trailing `const char *file, int
  line` like every other option-taking entry, so their contract-error
  reports and `WLX_DEBUG` warnings name the caller's line. The macros pass
  `__FILE__, __LINE__`; macro callers are unaffected. Migration: struct-form
  (C++) callers of those seven entries append `__FILE__, __LINE__`.
- **The `wlx_editor` document contract is frozen.** The document is the
  caller's contiguous byte buffer with an explicit length, permanently: the
  library never owns, copies or re-materialises it, and byte offsets into
  it are the shared coordinate system of the line index, the retained
  geometry, the undo journal and the edit span. Library-managed storage (a
  gap buffer, rope or piece table), if ever added, is a separate entry
  point over a document interface, never a change to this signature.
  Migration: none; nothing changes for callers.
- **A single-line inputbox is one row that scrolls horizontally; `.wrap`
  applies to multiline fields only.** A non-multiline field used to honour
  `.wrap` (the default `true`): tall enough, it showed several rows and
  blurred on Enter; one row tall, text past its right edge wrapped onto a
  row the field could not show, so the visible row jumped up and the caret
  vanished, and with `.wrap = false` the row was cut at the field edge with
  the caret pinned there and new text typed out of sight. Now a single-line
  field is always one visual row: text wider than the field scrolls
  horizontally, the caret stays in view on every caret move or edit (typing,
  HOME / END, arrows across either edge, click, paste, undo, redo), a drag
  held past either edge auto-scrolls, the horizontal wheel scrolls a focused
  overflowing row, the view returns to the start on blur, the horizontal
  `content_align` applies while the row fits and yields to the scroll while
  it overflows, and the row freezes at the per-run unit budget as before.
  `WLX_Inputbox_State` gains `scroll_x`. Text entering a single-line field
  (paste, typed text, a committed composition) drops its line separators,
  as a browser `<input>` does; a multiline field keeps them. Multiline
  fields and single-line fields whose text fits render exactly as before.
  Migration: where several rows were meant, set `.multiline = true` (or use
  `wlx_textarea`; Enter then inserts a newline); where one row was meant,
  drop `.wrap`.

#### Migrating from 0.8

In call-site order. Everything except an application's own backend table
compiles before you start: a v0.8 table is an error on GCC 14+ and clang
until step 7 (older GCC only warns, and `wlx_begin` then stops at its
contract-version check). Migrate the rest at your own pace before the next
minor.

1. **Align names.** `sed -E 's/\.widget_align\b/.slot_align/g; s/\.align\b/.content_align/g'`
   over your sources (`title_align` is untouched). Both old names still
   compile until the next minor.
2. **Unset spelling.** Write `WLX_UNSET` where you wrote `-1` or
   `WLX_FLOAT_UNSET` to mean "unset"; `-1` keeps working on every numeric
   field, `WLX_FLOAT_UNSET` until the next minor.
3. **Brightness `-1.0f`.** If a hover or disabled shift was exactly `-1.0f`
   (a full black shift), write `-0.999f`; `-1.0f` now means unset.
4. **Panel roundness under a custom theme.** A panel that relied on the
   literal sharp default while the theme has non-zero `roundness` passes
   `.roundness = 0`.
5. **Tooltip inset.** `.padding` on `wlx_tooltip_for` becomes
   `.content_padding` (old name compiles until the next minor).
6. **Menu `.width = 0`**, **widget `.width = 0` / `.height = 0`**, **panel
   `.title_align = WLX_ALIGN_NONE`**, **split sizes written as
   `WLX_SLOT_AUTO`**: only if you wrote these to mean "the default" - drop
   the field instead. A width or height computed from a fraction now
   collapses at 0 rather than filling the slot.
7. **Backend tables.** Append `void *user` to every callback and set
   `.contract_version = WLX_BACKEND_CONTRACT_VERSION`; or, for now, type the
   table `WLX_Backend_V1` and install `wlx_backend_from_v1(&table)`. An
   application that wrapped an adapter's text callbacks to scale styles
   installs one `wlx_set_style_transform` instead.
8. **Callers without designated initializers** (C++ translation units,
   table-driven builders) take `wlx_<widget>_opt_defaults()`, assign, and
   call the `_impl` function.
9. **Struct-form `_auto` begins, slot styles and the list clipper.** Append
   `__FILE__, __LINE__` to `wlx_layout_begin_auto_impl`,
   `wlx_grid_begin_auto_impl`, `wlx_grid_begin_auto_tile_impl`,
   `wlx_grid_cell_impl`, `wlx_slot_style_impl`, `wlx_grid_cell_style_impl`
   and `wlx_list_clipper_begin_impl` calls; macro callers change nothing.
10. **Compound `.content_padding = -1`.** On the inputbox, editor, split and
    panel, `-1` meant no inset at v0.8.0; it now means the widget's default
    (10, 10, 4, 2), the same as omitting the field. Write `0` where the
    flush look was wanted.
11. **Widget ids.** Hold ids in `WLX_Id` (`WLX_Interaction.id`,
    `WLX_State.id`, `wlx_focused_id()`). Storing one in a `size_t`
    compiles with no diagnostic, but on wasm32 it keeps 32 of the 64 bits
    and never compares equal again; on a wasm32 build clang's
    `-Wshorten-64-to-32` or gcc's `-Wconversion` finds such stores. Print
    ids with `PRIu64`.
12. **Persistent state.** Nothing changes while the live set stays under
    `WLX_STATE_EVICT_THRESHOLD` (4096). Above it, an id not requested for
    `WLX_STATE_MIN_AGE` frames (300) may come back zeroed: define
    `WLX_STATE_EVICT_THRESHOLD 0` for state that owns resources or must
    outlive long absences, and never keep a `WLX_State.data` pointer past
    the frame that returned it.
13. **SDL3 text input.** Call `wlx_sdl3_ime_hints()` before `SDL_Init`. The
    adapter no longer starts text input at init: it starts while an
    inputbox or editor has focus and stops when focus leaves, so with no
    field focused `ctx->input.text_input` stays empty. Code that read typed
    text outside a field reads key codes instead, or starts text input
    itself (the adapter stops it again at the next blur).
14. **Wrapped single-line fields.** A non-multiline inputbox is one visual
    row now, whatever `.wrap` says. A field that relied on wrapped rows
    (tall, `.wrap` default or `true`, no `.multiline`) adds
    `.multiline = true` or switches to `wlx_textarea`, which also turns
    Enter from blur into a newline; a one-row field drops `.wrap`.

### Added
- **Composition (IME) input on the inputbox, textarea and editor.** The
  platform's composition string lands in the widget's buffer at the caret
  as a tentative span - ordinary bytes to layout, wrap, the line index,
  caret-follow and the colour spans - underlined, with the caret inside it
  where the input method says (codepoints snapped to a grapheme-cluster
  boundary) and the selected clause in the selection colour. Each update
  replaces the span, and a frame holding the same string leaves it in place
  and reports no change; a commit lands where it began as one undo step of
  the new `COMPOSE` class, which never coalesces; a cancel leaves buffer and
  journal exactly as before; composing over a selection deletes it first as
  its own step; focus leaving with a span in place keeps the bytes and
  records the step a commit would have (a field not drawn on that frame
  does so the next frame it is drawn), and when focus moves straight into
  another text field the composition ends there: the backend gets one
  inactive anchor between the two owners and the entering field never
  shows the leaving field's string. While a span exists the keys and
  the mouse belong to the input method, and so does the frame it commits
  or is cancelled on: a confirming Enter or cancelling Escape the host
  reports there neither blurs the field nor reaches it as a key, and Tab
  does not traverse. The span follows the widget's length and
  `.revision` like the undo journal: an outside change forgets
  it without touching a byte. `wlx_text_composing(ctx)` reports a
  composition in flight for callers that mirror the buffer. Backends:
  `WLX_Text_Input_Area` and the optional `WLX_Backend.set_text_input_area`
  carry the focused editable widget's caret line, pushed from `wlx_end`
  only on change, with `wlx_text_input_area(ctx)` for hosts without the
  callback. SDL3: `SDL_EVENT_TEXT_EDITING` as state, focus-gated
  `SDL_StartTextInputWithProperties` (text or hidden password, multiline)
  and `SDL_StopTextInput`, `SDL_SetTextInputArea` at the caret (handed
  over again after the window moves on X11, where the input method holds
  a screen position), the
  composition ended when the window loses focus (the input method drops
  it there without an editing event), and
  `wlx_sdl3_ime_hints()` to call before `SDL_Init` so the platform draws
  no composition window (the SDL3 demos do); on X11 the helper also takes
  the environment's `LC_CTYPE` when the process still has the `"C"`
  default, without which Xlib's inline-composition path hangs on a
  composition with ASCII before non-ASCII text. Web host: a hidden text
  proxy at the caret receives composition and dead keys, which produced
  no text before. Raylib stays commit-only. `make perf-editor` gains
  composing and commit rows inside twice the typing bounds with no index
  rebuild, and a held row at the idle bounds with no index patch;
  `tests/test_ime.c` pins the no-composition identity of the three
  widgets and the composition behaviour in forty tests. The
  README's text-entry disclaimer is rewritten accordingly.
- **`WLX_DEBUG` report for decreasing advances.** A `measure_text_advances`
  chunk whose advances decrease (a font shaped right to left, or a lost
  splice) reports the new `WLX_ERR_BACKEND_ANSWER` (a backend answer
  outside its contract; the content-scale check below uses it in every
  build) once per site through
  the error handler before the clamp flattens it (every unit edge inside
  the chunk onto the first value below it); negative `spacing` is exempt,
  since an additive backend's prefix widths may legitimately dip there,
  and release builds clamp silently as before. `WLX_ERR_BACKEND` keeps
  its fatal meaning (no usable table at `wlx_begin`).
- **Coordinate units and content scale.** One Wollix unit is a logical
  pixel; the backend maps it to device pixels by its content scale (2.0 on
  a 2x display, 1.5 at a 150% setting). `WLX_Backend.get_content_scale`
  (optional, see the contract entry above) reports the scale; `wlx_begin`
  samples it once per frame, reports `WLX_ERR_BACKEND_ANSWER` and runs at
  1.0 for a value outside `[WLX_CONTENT_SCALE_MIN, WLX_CONTENT_SCALE_MAX]`
  (new configuration macros, 0.25 and 8.0), and bumps the text-geometry
  generation when the scale changes. `wlx_content_scale(ctx)` reads the
  frame's value. Root-rect helpers per backend: `wlx_raylib_root_rect()`
  (the screen size in units) and `wlx_sdl3_root_rect()` (the output size
  over the display scale); the README and every demo use them, and every
  demo opts its window into high density (`FLAG_WINDOW_HIGHDPI`,
  `SDL_WINDOW_HIGH_PIXEL_DENSITY`). The SDL3 adapter maps every geometry
  callback and the clip rect from units to pixels, rasterises its font
  variants at `font_size * scale` and returns measures in units, so text
  is crisp at any scale; the mouse goes through
  `SDL_RenderCoordinatesFromWindow`. The Raylib adapter reports the scale
  Raylib applies (`GetWindowScaleDPI` under `FLAG_WINDOW_HIGHDPI`); text
  crispness there is the application's atlas size (the API reference's
  "High-DPI with Raylib"). Both native adapters round clip-rect edges on
  their own, so a device-grid boundary between units never loses a pixel
  column. The web host answers a `content_scale` import with
  `devicePixelRatio`. Documented under "Coordinate space" in the API
  reference; the option tables now say "in units" where they said "in
  pixels".
- **Contract errors are reported in every build.** A caller-contract
  violation (more children than slots, a grid cell outside the grid, an
  end without a begin, a widget with no layout open, a count of zero, a
  required pointer that is NULL, the CONTENT-slot limit) reports through
  the context's error handler (`wlx_set_error_handler`, `WLX_Error`,
  `WLX_Error_Code`, `WLX_Error_Fn`, `wlx_error_count`) and then degrades
  the way API_REFERENCE "Error Reporting" tables: a zero-size rect at the
  layout's far edge for an overrun (the child contributes nothing to
  CONTENT measurement), an ignored placement for a grid cell outside the
  grid, a return for an unmatched end or pop, each container closed with
  its own end for an end of the wrong kind (a layout end on a scroll panel
  or an overlay, a scroll-panel or overlay end over a container still open
  inside it), a report at `wlx_end` for an id still pushed (every build;
  it was a `WLX_DEBUG` assert), the clip a still-open layout or scroll
  panel holds released at `wlx_end` (flat replay and immediate mode left
  the backend scissor on), the rows that fit the parent for a list clipper
  outside a scroll panel (a plain assert before), an id hashed from an
  empty path for a NULL call site passed to a struct-form entry (it was
  dereferenced: a crash in every build), the root rect for a widget
  with no layout open, 1 for a bad count, 1 px for a bad size, an inert
  widget for a NULL pointer. Under `NDEBUG` these used to index out of
  bounds without a word; a slot overrun's write past a CONTENT-tracked
  parent's measure buffer is gone. With no handler the default prints each
  distinct site once through the new `WLX_ERROR_PRINT` configuration
  macro (`WLX_ERROR_SITES_MAX` sites, 32) and aborts only in a build
  without `NDEBUG`, so debug builds still stop at the site. Every layout
  records its begin site; a report names the widget's line and the
  layout's begin line. The header's ASSERTION POLICY gains the third tier.
  `WLX_Layout.is_overlay_root` is replaced by `owner` (`WLX_Layout_Owner`),
  the tag the ends check.
- **`wlx_state_prune`.** Reclaims persistent state not requested for a
  caller-chosen number of frames (at least one, so the current frame's
  widgets always survive) and returns the count; the deterministic release
  point after a route change. `WLX_STATE_EVICT_THRESHOLD`,
  `WLX_STATE_MIN_AGE` and `WLX_STATE_RECYCLE` are `#ifndef`-overridable
  before the include.
- **Debug builds report a repeated state request.** Under `WLX_DEBUG`, a
  second `wlx_get_state` request for one id in a frame (a CONTENT layout
  or a stateful helper reached twice without `wlx_push_id`, two
  containers without `.id`) is reported once per call site: both requests
  share one block, which the interaction path's duplicate check could not
  see for widgets that have no interaction. A widget's interaction and its
  state share one id and are not a repeat; release builds are unchanged.
- **State counts in the perf frame.** `WLX_Perf_Frame.state` carries the
  state map's entries and slot capacity, and the live editor line indices
  and undo journals at frame end (a reclaimed widget's item, kept zeroed
  for reuse, is not counted); the gallery's benchmark CSV prints
  them and the desktop `WLX_PERF` dashboard reports each new peak on
  stderr.
- **Every backend text call in the perf frame.** `WLX_Perf_Text_Stats`
  counted measures only at the public `wlx_measure_text_slice`, so the
  layout pipeline's prefix measures, most of a text-heavy frame's backend
  traffic, never showed: a wrapped editor that re-measured lines on every
  frame read a steady 24 measures a frame while its frame time tripled.
  `measure_calls` and `measured_bytes` now count every `measure_text` /
  `measure_text_slice` call where the core makes it, and the new
  `advances_calls` / `advances_bytes` count the `measure_text_advances`
  fills; the gallery's benchmark CSV gains both columns. Readers of
  `measure_calls` see the true, higher numbers.
- **Per-span colour on the editor (syntax highlighting).** `wlx_editor`
  gains `.span_color` / `.span_color_user`: a callback
  (`WLX_Text_Span_Color_Fn` over a `WLX_Text_Span_Query`) that names the
  colour of the span starting at a byte offset, asked at draw time for the
  visible records only and never retained - the application owns the
  tokenizer and its state. The core clips every answered end to the
  document and the record, snaps it forward to a grapheme-cluster boundary
  (a cluster never draws in two colours) and advances one unit when it does
  not progress (an assertion under `WLX_DEBUG`); a zero colour draws in
  `front_color`, and any other colour takes the widget's disabled shift and
  opacity like its own colours. Pieces are placed from the retained
  advances, so caret, hit-test, selection and wrap are unchanged and steady
  frames measure nothing more (`make perf-editor` runs every workload
  coloured against the plain bounds); the one approximation is that a
  kerning pair across a colour edge is lost in the drawn glyphs, zero on
  monospace fonts and of the same class as a tab stop. The editor's tab
  walk and the new span edges are one core routine, the record piece
  drawer, beside the selection band. The dashboard's editor colours its C
  sample document through a demo-local tokenizer
  (`demos/dashboard/dashboard_syntax.h`). Not part of the breaking group;
  the fields are additive.
- **Calling from C++.** The public halves of `wollix.h` and
  `wollix_editor.h` carry C linkage (`extern "C"`) and parse as C++11 (one
  extension, anonymous structs inside a union, that every compiler accepts
  outside `-pedantic-errors`), so a C++ translation unit includes them as-is
  and links against the implementation compiled as C11 in one C translation
  unit. The three backend adapters carry the same guards for uniformity but
  stay includable only in that C translation unit, since they are
  `static inline` bodies over implementation internals; defining
  `WOLLIX_IMPLEMENTATION` from C++ is not supported. The
  documented path is `wlx_<widget>_opt_defaults()`, assign, call the
  widget's `_impl` entry; README "Using from C++" and API_REFERENCE
  "Calling from C++" carry the rules, the example and the entry table.
- **C++ spellings of the literal helpers.** `WLX_RGBA` and every
  `WLX_SLOT_*` macro expand under `__cplusplus` to a brace-initialised
  prvalue (`WLX_SLOT_LIT` picks the form per language), with the casts
  C++11 list-initialisation needs for `int` arguments; the C expansions are
  unchanged. `WLX_SIZES` stays C-only and documents the named-array form.
- **`from_defaults` marker.** Every option struct ends with
  `bool from_defaults`, set by its defaults macro and so by the defaults
  function and every copy. Under `WLX_DEBUG` a struct that reaches a widget
  entry with the flag clear (a zero-initialised struct, which holds zeros
  where the defaults are non-zero) warns once per call site, naming the
  entry and the defaults function to start from; release builds never read
  it. SENTINEL.md documents the rule.
- **C++ gate in `make test`.** `tests/test_cpp_path.cpp` is a C++11 caller
  over the public headers and the mock backend, linked against the
  implementation compiled as C11; `CXX` follows `CC` unless set in the
  environment or on the command line (a `CC` naming clang picks clang++,
  anything else g++) so the CI matrix covers both front ends.
- **CMake package.** A root `CMakeLists.txt` exports the header-only target
  `wollix::wollix`, which carries the include path, C11 and the compiler
  flags the option macros need (`-Wno-override-init` and
  `-Wno-override-init-side-effects` gated to C on gcc,
  `-Wno-initializer-overrides` on clang, `/Zc:preprocessor` on MSVC, and
  `/std:c11` on MSVC where CMake is older than 3.20), for
  `find_package(wollix CONFIG)`, `add_subdirectory` and `FetchContent`. The
  version is read from `WOLLIX_VERSION`; the config file is
  `SameMinorVersion` while the major version is 0. `WOLLIX_BUILD_TESTS`
  registers the `make test` binaries with CTest and `WOLLIX_BUILD_DEMOS`
  builds the Raylib and SDL3 demos when found; both default on only when
  Wollix is the top-level project. The Raylib demos find Raylib as a CMake
  package or a plain install (`WOLLIX_RAYLIB_DIR`); `WOLLIX_FETCH_RAYLIB`
  (off by default) downloads and builds Raylib 5.5 from source when
  neither is found. The Makefile stays the developer tool
  and CI runs both (README "Using CMake", CONTRIBUTING "Building and
  tests").
- **Test tree builds where VLAs and `<unistd.h>` do not.** The dashboard
  table's row-size array is a fixed buffer with a documented row cap, and
  the test harness probes the terminal with `_isatty` under `_WIN32`.
- **`ASAN_DETECT_LEAKS`.** `make test-asan` takes the leak-detection switch
  as a variable (default on) so hosts without LeakSanitizer keep the
  address and undefined-behaviour checks.
- **macOS CI leg.** `test-macos` runs the unit suite, the warnings-as-errors
  set and the sanitizer runner on `macos-latest`.
- **Two compiler gates.** The bare-WASM build compiles with `-Wall -Wextra`
  and fails on a 64-to-32-bit narrowing (`-Werror=shorten-64-to-32`): wasm32
  is the one target where `size_t` is 32 bits, and an id stored in a
  `size_t` there left the Pages demo deaf to input for four days with every
  gate green. Every repository build adds `-Wundef`, so a value-tested `#if`
  placed before its macro's definition warns (and fails the
  warnings-as-errors legs) instead of compiling its block out.
- **Windows/MSVC CI leg.** `test-windows` configures the CMake project,
  builds the Debug configuration (asserts live, as in `make test`) and runs
  CTest under MSVC (C11 mode, the conforming preprocessor, the C++ gate
  under `cl`) on `windows-latest`; the death-check binary stays
  POSIX-only. The test tree and the dashboard theme no longer
  rely on compound literals in static initializers, which MSVC C rejects.
- **vcpkg overlay port.** `ports/wollix/` (manifest and portfile, header-only,
  tests and demos off) installs the five headers and the CMake config as
  `wollix::wollix` through `vcpkg install wollix --overlay-ports=ports`; it is
  written for the release tag and is the copy submitted to the registry
  after tagging (`ports/README.md`).
- **MSVC build requirement documented.** `/std:c11 /Zc:preprocessor`
  (Visual Studio 2019 16.8 or later); the conforming preprocessor is needed
  for `wlx_layout_begin_s`. The Windows CI leg above proves the set.
- **`wlx_set_style_transform`.** A context-level transform (function plus
  user pointer) that the core applies to the `WLX_Text_Style` immediately
  before every text callback - draw, measure and advances - and nowhere
  else, so widget options, the command buffer and retained geometry hold
  nominal styles while the backend sees only transformed ones. This
  replaces the pattern of wrapping an adapter's five text callbacks
  identically (the rule the 0.7.0 caret-drift fix documented, and which
  nothing could enforce): the dashboard and gallery Raylib font scales are
  one transform each now. Every call counts as a measurement-environment
  change, so the editor's retained geometry is rebuilt on the next frame.
- **Option defaults as values.** `wlx_<widget>_opt_defaults()` returns each
  option struct's defaults exactly as its macro installs them, one function
  per struct (26 in the core, `wlx_editor_opt_defaults` in the editor
  header). This is the call surface for code that cannot repeat designated
  initializers - take the defaults, assign, call the `_impl` function. The
  macros stay the C11 surface.
- **Undo and redo in the inputbox, textarea and editor.** Every edit made
  through a text widget lands in a per-widget undo journal in the core;
  command+Z steps back and command+Shift+Z or command+Y steps forward
  (repeating while held), restoring the bytes and the caret pair exactly,
  selection included. Typed, Backspace and Delete runs coalesce into one
  step; arrows, caret-moving clicks, Enter, Tab, paste, cut, word and
  selection deletes and an undo itself start a new one; a new edit clears
  redo; `read_only` rejects the chords and `password` fields keep no
  journal. The journal is bounded per widget by the new `#ifndef`-guarded
  `WLX_TEXT_UNDO_ENTRIES` (512) and `WLX_TEXT_UNDO_BYTES` (256 KB), whole
  oldest steps evicted first and a single oversize step still kept;
  `WLX_TEXT_UNDO_ENTRIES 0` compiles the journal out. History is dropped
  when the buffer changes outside the widget: length changes are detected,
  and `WLX_Inputbox_Opt` gains `.revision` for same-length rewrites, as the
  editor already had. The editor's undo replays through the same edit
  primitives as a keystroke, so its retained geometry, wrapped bottom
  anchor and caret-follow carry over unchanged. See WIDGETS.md "Undo and
  redo".
- **Multi-key text fuzz.** `tests/test_fuzz_text.c` runs random op
  sequences (typed text from ASCII to combining-mark clusters, ZWJ emoji
  and regional-indicator pairs; deletion, motion and selection keys with
  their modifiers; the clipboard, undo and redo chords; presses, drags,
  the wheel; compositions that commit or cancel) over the inputbox, the
  password field, the textarea and the editor, wrapped and not, in 48-byte
  and larger buffers. Every frame checks the length, valid UTF-8, the caret
  pair on unit boundaries and the editor's line index, which must be
  patched by every edit and never rebuilt; each round ends by undoing to
  the history's base and redoing to its tip. Fixed seeds gate `make test`
  and `make test-asan`, a self-check proves every op class is reached in
  every mode, and one time-seeded round per mode prints its seed if it
  fails; printed seeds join a regression table that runs them as printed.
- **`make docs-check`.** `tools/docs_check.py` compiles every C and C++
  example in README.md and docs/ against the headers (an unknown field, an
  undeclared `wlx_` name or a missing header fails), compiles and links the
  README's C/C++ pair, resolves every anchor, checks that every `wlx_` /
  `WLX_` name the docs use exists, keeps the option-struct and short-name
  registries in step, and checks every option table's defaults against its
  struct's defaults function. CI runs it in the Raylib job.
- **SDL3: an SDL_ttf 3.3 leg and a release build.** CI's SDL3 job runs
  against SDL_ttf 3.2.2 and against 3.3.0 (pinned by commit until it is
  tagged), the version with the font variants, the text cache and the
  advances callback; `make test-sdl3` now links SDL_ttf and pins that text
  path, the composition state, the composition string's whole-codepoint
  cap and scissor edges at scale 1.5. `make check-sdl3-ndebug` compiles the
  SDL3 targets with `NDEBUG`, `-O2` and `-Werror`.

### Fixed
- **The editor keeps its undo history across typed text and Delete in one
  frame.** A frame that typed text and then pressed Delete or Ctrl+Delete
  near the start of the document, the delete removing more bytes than the
  offset where the typed text ended, merged its edits into a byte span
  with an end far past the document. The editor read that as a change
  made outside the widget: it rescanned the whole document for its line
  index, dropped its retained line geometry and cleared the undo history.
  An undo or redo of a step holding such a pair took the same path. The
  span is now right, and the frame patches the index like any other edit.
  In v0.8.0 and earlier, which had no undo, the cost was the rescan alone.
- **Option tables show the stored default.** The panel's `title_font_size`,
  `title_height` and `capacity`, and the `content_padding` of the panel,
  the split, the inputbox and the editor, were documented as the value the
  widget resolves while the struct holds `0` or `WLX_UNSET`: code that read
  `wlx_panel_opt_defaults().title_height` found 0, not 32. Every option
  table now shows what the struct holds, the resolved value following in
  parentheses (`WLX_UNSET` (10)), and names its struct.
- **An auto layout's gap sits between its slots.** `wlx_layout_begin_auto`
  and the auto grids put the gap in front of each slot after the first,
  inside that slot, where every other layout puts it between adjacent
  slots. A child that fills its slot therefore touched the one before it,
  and every slot but the first was one gap taller; a child with a fixed
  height was centred in that slot, so the first gap came out half as wide
  as the rest; a FLEX or AUTO slot after a gap ran past the layout's edge
  by the gap; and an auto grid whose cells were placed out of row order
  lost the gap from its first row. Each slot now starts after the gap and
  is its own size, so an auto layout with fixed slot sizes places its
  children exactly where the fixed layout with the same slots does. The
  content height and the scroll extent do not change (since v0.3.0).
- **FILL and the scroll-panel getters inside an overlay answer for the
  overlay.** A layout nested in an overlay resolved `WLX_SLOT_FILL`
  against the window, or against the base-layer scroll panel when the
  overlay was declared inside one, so one overlay sized its FILL slots
  by where it was declared: in a 200-unit overlay a FILL slot was 300
  units tall at the root of a 300-unit window and 120 inside a 120-unit
  panel. FILL now resolves against the innermost scroll panel of the
  overlay's own layer, else the overlay's body, as the overlay's own
  slots already did. `wlx_get_scroll_panel_viewport` and
  `wlx_get_scroll_panel_offset` answer for the current layer too: inside
  an overlay with no panel of its own they return `{0}` and `0` rather
  than the panel underneath, and `wlx_list_clipper_begin` there reports
  `WLX_ERR_BAD_ARGUMENT` and builds the rows that fit its parent, as
  outside any panel, rather than clipping against a panel that scrolls
  another layer (since v0.8.0).
- **SDL3: sharp outlines and thick diagonal lines keep their
  thickness.** The SDL3 adapter drew every sharp outline (a widget border
  at `roundness = 0`) one pixel wide whatever its `border_width`, while a
  rounded outline of the same width drew its full width; and a diagonal
  line (a checkbox's check mark) drew one pixel wide at any thickness. A
  sharp outline now lies inside its rect at its width, as a rounded one
  does, and a thick diagonal line is a quad of its width. A headless test
  binary, `make test-sdl3` (SDL's offscreen video driver and software
  renderer, not part of `make test`), pins both, and CI runs it.
- **SDL3: a replacement window and an SDL re-init keep text input and the
  event watch.** The adapter kept its window state in 18 file-scope
  variables, and binding a new renderer reset two of them. A context
  re-bound to a replacement window with `wlx_context_init_sdl3` therefore
  kept the old window's "text input started" flag, and the core, which
  pushes the composition anchor only when it changes, never told the new
  window: a field that kept its focus took no typed text. And the event
  watch was installed once per process behind a flag, so after an
  `SDL_Quit` / `SDL_Init` cycle (which drops it) the wheel, committed text,
  composition and key repeats stopped arriving. The window state is now one
  struct that `wlx_backend_sdl3` resets to its defaults,
  `wlx_context_init_sdl3` removes and re-adds the watch and clears the
  context's last pushed anchor, and `make test-sdl3` pins both cases.
  Code that read the adapter's private renderer variable,
  `g_wlx_sdl3_renderer`, reads `g_wlx_sdl3.renderer`.
- **SDL3: a frame's committed text ends at its first overflow, as on
  Raylib and the web.** `text_input` is documented as a stream whose
  first codepoint that does not fit is dropped with the rest of the
  frame's burst. The SDL3 adapter truncated each event on its own and
  kept appending later events that fit, so a frame that overflowed could
  deliver text with a gap in the middle. It now stops at the first
  overflow, as the Raylib adapter and the web host already did. All three
  share the rule through a new core helper, `wlx_utf8_append_whole`, beside
  `wlx_utf8_floor` (the web host has the same cut as `utf8Floor`).
- **`WLX_TEXT_STYLE_DEFAULT` compiles as C++.** It was the one public
  literal macro without a `__cplusplus` spelling, so a C++ caller got a
  C99 compound literal with designated initialisers (rejected by
  `-pedantic-errors` before C++20, and by MSVC's C++). It now has the
  brace-initialised twin the other literal helpers have, and the C++
  gate (`tests/test_cpp_path.cpp`, Makefile and CMake) builds with
  `-pedantic-errors`, so a future literal macro without its twin fails
  it. Under that flag clang++ also rejected `WLX_Layout`, whose anonymous
  union declared its two arms' struct types in place (a C++ extension);
  the arms are now the named types `WLX_Layout_Linear` and
  `WLX_Layout_Grid`, with the same members (`l->linear.x` and
  `l->grid.x` read as before).
- **Popup rows and the tooltip text fade once.** A dropdown's and a menu
  button's row text took the theme opacity and the opacity stack twice
  (the popup resolved its colour, then each row, an ordinary button,
  resolved it again), so under `theme.opacity = 0.5` the rows drew at a
  quarter alpha beside a face at half, and a menu item with its own
  `.front_color` drew at twice its neighbours'. The rows now resolve once
  from the popup's own colour and opacity: they match a plain button and
  still fade with the popup's `.opacity`. The tooltip's text, which took
  no opacity at all, now fades with the theme and the stack; its box,
  like all popup chrome, stays unscaled.
- **A theme built from its global block draws every widget.** Nine of
  `WLX_Theme`'s per-widget overrides documented a fallback the code never
  applied, so a theme written from scratch drew an inputbox and editor
  caret and focus border in a zero (transparent) colour, a slider with a
  zero-height track and a zero-width thumb in zero colours, a checkbox
  check in a zero colour, and a scroll panel with a zero-width bar. Each
  zero override now takes its documented fallback, at every reader: the
  focus border the accent; the caret, the slider's thumb and label and
  the check the foreground; the slider track the colour midway between
  the surface and the border (the toggle's and the progress bar's tracks
  follow it); the slider track 6 px and thumb 14 px; the scroll panel's
  bar 10 px, as the inputbox's and the editor's already were. The three
  per-widget border widths keep their behaviour (negative is unset, 0 is
  no border) and their comments now say so. The bundled presets set every
  field, so no preset's look changes.
- **`WLX_Theme.radio.label` is read.** It was declared and set in every
  preset but never read; a radio's label colour now falls back to it
  before the foreground.
- **Word motion and the double-click word never split a cluster.** The
  backward word step and the word bounds scanned bytes, so a space
  carrying a combining mark (one grapheme cluster) was cut in two:
  Ctrl+Left and Ctrl+Backspace after it stopped at its mark, and a
  double-click on the word after it also took the space and the mark. The
  backward step now walks clusters, classed by their first byte, and the
  word bounds round up to a cluster boundary, so such a space behaves as a
  plain space in the inputbox, the textarea and the editor.
- **`wlx_utf8_strlen` stops at the terminator.** A string ending in a
  truncated multibyte sequence (a lead byte the terminator cuts short)
  made the count step over the terminator and read past the string,
  since v0.1.0. The count is now bounded by `strlen`, with a cut-short
  lead counted once, as `wlx_utf8_slicelen` counts it. The core never
  calls it; the SDL3 adapter's legacy `measure_text` does.
- **A frame after an unbalanced one starts clean.** A frame that left a
  layout open (its `wlx_end` reports that) made any report raised in the
  next `wlx_begin` - a NULL input handler, an unusable content scale -
  name that stale layout as its site. A frame that left an auto-height
  scroll panel open made the next frame's `WLX_DEBUG` checks treat its
  root layout as inside the panel and warn about its FLEX and FILL
  slots. `wlx_begin` now resets the per-frame pool before its first
  check and stops tracking the panel.
- **A press and a Tab in one frame no longer lose focus.** When a pointer
  press and a Tab (or Shift+Tab) arrived in the same frame, the Tab walk's
  target took focus and then dropped it again on the press, in its own
  query. If it was queried after the pressed field, no field ended
  focused: the pressed field showed focus for that frame and lost it with
  no blur edge. A press on the focused field also gave that field a blur
  and a focus edge in one frame. A button target kept the keyboard ring
  through the press, so the ring could sit on a button while a field had
  typing focus. Now a fresh press decides the frame's focus: the Tab does
  not walk the ring, and it is dropped unless the press landed on a
  focused editor, which still types it. Held Tab (auto-repeat) with a
  click reached this, as did a slow frame that collected both events.
  Present since keyboard traversal was added in v0.8.0.
- **Widget ids no longer collide across call sites.** Two stateful widgets
  a few source lines apart inside one `wlx_push_id(row)` loop resolved to
  the same id from row 65 on (the combine added the stack value linearly
  beside the shifted site hash, so a line step was undone by a pushed value
  about 64 lower), and an id stack `[0, b]` hashed like `[b]`, so a reusable
  widget called inside a loop from index 0 met its standalone call. Either
  way two widgets shared one state block, or a release build hit the
  state-size guard's abort. The id stack now stores per-push mixed running
  hashes from a nonzero seed and the combine passes through a full-avalanche
  mix (splitmix64), which also makes the stack read O(1); `WLX_DEBUG`
  builds report two sites that share one key. Sites in two files met too,
  at every id-stack depth: the site hash added the line to a linear hash
  of the path, so a header and its `.c` (or `.m`) shared ids 165 lines
  apart (`.cc` / `.hh`: 5,610), and two paths of equal length such as
  `ab.c` / `bA.c` shared every id. The path is now hashed with FNV-1a and
  mixed before the line is added, which also stops the contract-error
  print-once key from merging such sites. `tests/test_widget_id.c` pins
  every case.
- **String ids no longer collide.** `wlx_hash_string`, which container
  `.id` scopes push, was djb2: `"ab"` and `"bA"` gave one value, so two
  containers with those ids at one call site were one scope, and 5,828 of
  the 9,025 two-character printable strings shared their value with
  another. It is now FNV-1a 64 (`NULL` still hashes to 0). Present since
  `wlx_hash_string` was added in v0.2.0.
- **MSVC `/W4` warnings in the header.** The U+FFFD writer copies its three
  bytes instead of casting constants above 127 to `char` (C4310), and two
  `int` font sizes are cast where a `float` is wanted (C4244). No behaviour
  change.
- **Layout `.clip` gates the pointer.** A `.clip` layout cropped its
  children's drawing but not their hit zones: the cropped part of a widget
  could still be hovered, pressed and dragged, and under topmost-wins
  arbitration a clipped-away widget declared later took the click from a
  visible one declared earlier. The clip walk that hit-testing and
  scroll-panel nesting share (`wlx_enclosing_clip`) now counts open `.clip`
  layouts alongside scroll panel viewports and overlay roots, so hover,
  press, drag, the focus ring and tooltip anchors stop at the clip rect; a
  scroll panel inside a clip layout is scissored to the intersection and the
  clip is re-armed after the panel ends (siblings declared after a nested
  panel were drawn unclipped). Four tests in `tests/test_layout_clip.c`.
- **Scroll panels take the wheel only where they are visible.** A panel's
  wheel ownership was raw containment on its viewport, so a panel cropped by
  a `.clip` layout or scrolled out of an outer panel scrolled through its
  invisible part and starved the visible sibling under the pointer; the
  scroll panel bar and the text-widget scrollbar thumb also lit their hover
  tint there. All three now go through the same container clip as hover and
  press.
- **Auto-counted layouts honour `.clip`.** `wlx_layout_begin_auto` accepted
  the option but never installed the scissor or joined the clip walk, so its
  overflowing children were drawn and stayed interactive; both begins now
  share one clip path. Two tests.
- **`.interact` works on the auto-counted begins.** `wlx_layout_begin_auto`,
  `wlx_grid_begin_auto` and `wlx_grid_begin_auto_tile` with `.interact`
  crashed at v0.8.0 (a NULL call site was hashed). With the call site they
  now record, each gets a stable per-site id, and hover, click and
  `interact_out` resolve as on `wlx_layout_begin`.
- **Keyboard focus skips widgets that are clipped away, and the ring stays
  inside the clip.** A widget scrolled out of its panel or cropped away by a
  `.clip` layout remained a Tab stop with no ring, so keystrokes reached an
  invisible widget; it is no longer a stop. The ring is clamped to the
  container clip around the focused widget (a scroll panel viewport, a
  `.clip` layout, or a popup's own rect), so a partially cropped widget's
  ring wraps its visible part instead of stroking over the neighbouring
  content, and a widget filling its popup gets a ring that hugs the popup
  edge. Two tests in `tests/test_tab_traversal.c`.
- **An out-of-range `.span` takes one slot.** A negative `.span` or
  `WLX_UNSET` (a huge `size_t` once converted) wrapped the slot sums: an
  auto layout wrote that many offsets past its buffer, and a fixed layout
  or a grid passed its overrun check and rewound, so later children drew
  over earlier ones. A span above `WLX_MAX_SLOT_COUNT` is now reported
  (`WLX_ERR_BAD_ARGUMENT`) and takes one slot, in the slot fetch and in
  `wlx_grid_cell`. Span 0 (what a zeroed option struct carries) takes one
  slot silently, as `wlx_grid_cell` already did, instead of a zero-size
  cell (or a debug abort on an auto or full layout). A nested layout with
  `.span > 1` now credits its CONTENT measurement to the first slot of its
  span, like a widget, instead of the last. Four tests.
- **A negative `.gap` reads as 0 on every layout.** v0.8.0's split clamped a
  negative gap to 0, but the other containers used it as written: `-1`
  overlapped adjacent cells by one unit and `WLX_FLOAT_UNSET` collapsed the
  layout (the split's first pane went to zero width). A container gap now
  follows Rule U with unset = 0 on `wlx_layout_begin`,
  `wlx_layout_begin_auto`, the three grid begins, `wlx_overlay_begin`,
  `wlx_split_begin`, `wlx_panel_begin` and the `wlx_create_*`
  constructors, so `-1` keeps working as "unset" on gaps too. No report: a
  computed gap that goes negative reads as 0 like any other non-negative
  Rule U field.
- **A grid's first frame past the offsets buffer keeps its row offsets.**
  `wlx_create_grid` reserved its row offsets, then its column offsets, and
  wrote the rows through a pointer taken before the second reservation. On
  the frame the two outgrew the slot-offsets buffer, the rows went into the
  freed block (wrong row positions, or a crash under an allocator that
  moves the block). A CONTENT layout under a lowered
  `WLX_OFFSET_STACK_LIMIT` (or a raised `WLX_CONTENT_SLOTS_MAX`) read its
  slot kinds from a stale offset the same way once the solver grew the byte
  scratch. Scratch reservations now return an index and every pointer is
  re-derived at its use. A grid test and a new
  `tests/test_offset_stack_override.c` pin both.
- **Ctrl+Alt is not an editing chord (AltGr typing on Windows).**
  Browsers, SDL3 and GLFW report AltGr on Windows as Ctrl+Alt, and the
  key still types the layout's character, but `wlx_mod_command_down` took
  any Ctrl as the command modifier: AltGr+Z undid and then typed, and
  AltGr+A selected all and replaced the document with one letter. Off
  Apple the command modifier is now Ctrl with Alt up. An application that
  relied on Ctrl+Alt+letter as an editing chord loses it, as in native
  Windows edit controls.
- **WASM: the page pool no longer serves a request above 1 MiB from a 1 MiB
  block.** `wlx_wasm_pool_alloc` clamped every request to its top class
  and `wlx_wasm_pool_realloc` kept the same block across growths inside
  it, so a general-group arena (commands, scratch, layouts) growing past
  1 MiB wrote past its block: a frame with more than about 20,000 draw
  commands corrupted the heap of the bare-WASM build. A request above the
  top class now gets a block of its own size, outside the classes, and is
  handed to `free()` when released. Since v0.3.0.
- **SDL3: carets and colour spans sit on the glyph cells the text is
  drawn in.** The SDL3 adapter's `measure_text_advances` read SDL_ttf's
  cluster rects as advances, but a cluster rect is the glyph's ink box,
  so every position inside a line sat one left bearing too far right (and
  the line end at the last glyph's ink edge). A caret in the middle of a
  line landed on the next character, and with a `span_color` callback
  each coloured piece was drawn shifted right, so the line's last piece
  ran under the caret. The adapter now reports the shaped pen position
  (the rect minus the glyph's bearing, the run end from
  `TTF_GetTextSize`) and stops its fill at a glyph it cannot place, such
  as a ligature alternate, so the core measures the rest. A wrapped
  editor measures that rest once and keeps the line's geometry like any
  other's, instead of measuring it again on every frame (the dashboard's
  C sample, whose `//` and `->` are JetBrains Mono ligatures, took 3.4 ms
  a frame wrapped against 0.6 ms unwrapped; an idle frame now makes the
  same backend calls in both modes). Since v0.7.0.
- **The text caret sits in the gap between two glyphs.** The inputbox,
  textarea and editor drew the 2-unit caret 2 units past its cell
  boundary. With advances that report the cell boundary (every backend,
  SDL3 after the fix above), that put it on the next glyph's ink for
  nearly every character pair: in JetBrains Mono at 13 px, 98% of pairs
  (a caret before `D` covered its stem). The caret is now centred on the
  boundary. `WLX_TEXT_CARET_PADDING` keeps reserving its room past the
  line end, so wrap widths and scroll extents do not move.
- **An empty wrapped editor draws its caret.** The wrapped caret was
  placed from the window records alone, and an empty document builds none,
  so a focused empty editor with `.wrap = true` showed no caret. It now
  sits at the text origin, as in the linear editor.
- **Text that starts with a UTF-8 continuation byte no longer aborts a
  `WLX_DEBUG` build.** A label, button or inputbox whose text began with a
  byte in 0x80-0xBF (a Latin-1 file, a truncated paste), and a click or
  arrow Down onto such a line in the editor, failed a line-start assert
  that tested the raw byte. The text pipeline treats a stray continuation
  byte as a unit of its own and lays it out, so the check is gone (since
  v0.7.0).
- **A menu button's face is as tall as a button's.** Its resolver handed
  the typography step a throwaway `min_height`, so the face never got the
  font-size floor the button and dropdown faces get: 1 px tall in a
  CONTENT slot (a panel body), the slot's height in a short fixed slot
  (since v0.8.0).
- **`wlx_overlay_begin` honours a uniform `.content_padding`.** Its default
  macro did not install the content-padding defaults, so the four
  per-side fields were 0 rather than `WLX_UNSET`, and a per-side value
  beats the uniform one: `.content_padding = N` and
  `WLX_PADDING_USE_THEME` inset nothing unless all four sides were also
  set to `WLX_UNSET` (since v0.8.0).
- **The `WLX_DEBUG` split tracker stays in bounds and reports its pairing.**
  Its checks were plain asserts on a fixed eight-level table that no frame
  reset. With `NDEBUG` also defined, a stray `wlx_split_next` wrote before
  the table and the next `wlx_split_begin` crashed, and a `wlx_split_end`
  missing every frame walked off it and overwrote the warning callback;
  nesting splits nine deep asserted. A next or end with no split open, and
  an end without a next, now report `WLX_ERR_UNBALANCED_END` through the
  error channel; levels past `WLX_DBG_SPLIT_DEPTH_MAX` (8) are counted
  but not tracked, and the depth resets every frame (since v0.2.0).
- **`wlx_grid_cell` on an auto grid grows it.** A placement on a row the
  auto grid had not grown yet (including `(-1, -1)` with a span at a row
  start) was reported and ignored in every build; v0.8.0's release builds
  placed it, growing the grid, and its debug builds asserted. The rows of
  an auto grid are no longer a bound: the slot fetch grows them. Columns,
  and `WLX_MAX_SLOT_COUNT`, still are.
- **Dynamic layouts nest inside an auto layout.** A `wlx_layout_begin_auto`,
  `wlx_grid_begin_auto` or list clipper in an auto layout's body placed
  correctly, but a build without `NDEBUG` stopped at an `assert` when the
  outer layout took its next slot (since v0.3.0). The check is gone: the
  begin / end stack keeps every open layout's offsets in place. The one
  order rule left, for the low-level `wlx_create_layout_auto` and
  `wlx_create_grid_auto`, is in the API reference.
- **`wlx_panel_begin` honours `.rounded_corners`.** The panel forwarded its
  container chrome to its body layout but left out the corner mask, so a
  panel asked to round only some corners rounded all four (since
  v0.6.0).

### Changed
- **A NaN in a Rule U field reads as unset.** Half the library's reads of
  a non-negative Rule U field (`width`, `height`, `border_width`,
  `roundness`, `opacity`, the paddings, ...) tested `>= 0` and half
  tested `< 0`, so a NaN took the default at some fields and passed
  through into the geometry at others. Every read now goes through
  `wlx_is_negative_unset`, which is `!(x >= 0)`: a NaN takes the field's
  default everywhere. Every other value reads as before.
- **A widget keystroke patches the editor's line index from its edit span.**
  The index of hard line starts is no longer rescanned over the whole
  document after every widget edit: entries before the edit keep, the
  dirty bytes are re-derived with the rebuild's own separator grammar, and
  entries after the edit shift by the delta, exactly equal to a rebuild (a
  test contract over the LF, CRLF and mixed corpora, fifteen named
  separator shapes and 50,000 randomised documents). The first frame and a
  guard-detected external change (`.revision`, an unexplained length
  change, a failed hard-line-start probe) still rebuild. On the 10 MB /
  1,000,000-line acceptance document a keystroke at offset 0 drops from
  8.0 ms to 3.5 ms on the reference machine (the 6.8 ms rescan replaced by
  a 1.6 ms shift of the offsets after the edit, beside the 1.6 ms buffer
  memmove); `make perf-editor` now prices its edit floor as memmove plus
  index shift and asserts that typing frames never rebuild.
- **Text geometry is logical-order, left to right, by contract.** Every
  consumer of a line's advances (fit, caret, hit test, selection, colour
  spans, wrapped rows, the windowed origin) maps a byte offset to a
  non-decreasing x and back; `measure_text_advances` fills advances in
  logical byte order from the shaped pass the backend draws with, and the
  core clamps any other order. Right-to-left runs render in logical order
  (mirrored on the native adapters; the web host's canvas reorders the
  drawn run while caret geometry stays logical). An application must not
  set a right-to-left shaping direction on a font it hands to Wollix
  (SDL3: no `TTF_SetFontDirection` other than left to right). A future
  visual-run layer keeps the same per-run primitive and carries a
  direction as an additive `WLX_Text_Style` field, so the frozen backend
  contract does not change for it.
- **Slot boundaries snap to the device-pixel grid, relative to their
  layout's origin.** The layout's integer snap of slot boundaries now
  snaps to multiples of one device pixel in units
  (`floorf(v * scale + 0.5f) / scale`), measured from the layout's origin.
  At content scale 1.0 the arithmetic is exact and every boundary the
  layout snapped before is bit-identical; at 1.5 or 2.0 boundaries land on
  the device grid instead of the unit grid, so adjacent fills do not seam.
  Auto-grid rows, whose growth never snapped, snap too: a fractional row
  size or gap at 1.0 now lands on whole units, as in every other layout.
  Origins (padding, alignment, the scroll offset) are not snapped, so at
  1.5 a padding of 5 units puts the boundaries inside it on half device
  pixels.
- **`WLX_HARD_ASSERT` and `WLX_UNREACHABLE` print through `WLX_ERROR_PRINT`.**
  Their text reaches the bare-WASM browser console (the shim maps the macro
  to `puts`; its `fprintf` is a no-op), where they aborted without a word
  before. Native targets see the same `file:line: wollix fatal: ...` line
  on `stderr` as before.
- **Wrapped text breaks at word boundaries.** Every wrapped build - labels,
  buttons and captions with `.wrap`, the textarea, the multiline inputbox
  and the editor's wrapped mode - now ends a row after the last space or
  tab that fits instead of at the last codepoint that fits; a word wider
  than the row still breaks inside it. In display text (labels, buttons,
  captions) whitespace that overflows the width hangs on the row it
  follows, so no row after a wrap break starts with whitespace and a word
  that fit is never moved; in editable text (the textarea, the multiline
  inputbox and the editor's wrapped mode) an overflowing space or tab is
  cut or rejected like any other unit - the word before it moves down with
  it, or the whitespace opens the next row at column zero - so every row
  fits the field and a caret inside trailing whitespace is always drawn. A
  wrapped row's alignment width (the record's `advance_w`) is its ink
  extent without trailing whitespace, so centred and right-aligned wrapped
  rows sit on their glyphs, and hanging whitespace opens no scissor. The
  same input produces different rows than 0.8.0, and the CONTENT height of
  a wrapped label containing spaces can grow by a row. Opportunities are
  whitespace only: no ideographic break-anywhere or hyphen classes yet. The
  retained editor geometry and the measuring scan share the rule
  (`tests/test_word_wrap.c`; the equivalence, parity and re-entrancy suites
  run spaced prose in wrap mode; caret-visibility pins in
  `tests/test_input_multiline.c` and `tests/test_editor_wrap.c`); the
  editor perf gate holds unamended.
- **Text units are grapheme clusters.** Caret motion (LEFT/RIGHT, the
  UP/DOWN landing column, clicks and drags), BACKSPACE and DELETE, hit
  tests, wrapping, the password mask and the editor's retained geometry
  step by an approximated extended grapheme cluster instead of a
  codepoint: combining marks, ZWNJ/ZWJ, variation selectors, emoji
  modifiers and tags join the unit before them, a pictographic joins a
  ZWJ before it, regional indicators pair up, and controls and malformed
  bytes never join. One Backspace after a ZWJ family, a flag or a
  decomposed accent removes the whole cluster; the caret never rests
  inside one (an app-set offset inside a cluster floors to its start);
  no wrap row, advances chunk or measure origin splits one; a paste
  truncated by the buffer capacity drops a partial cluster rather than
  landing it. Deleting a combining mark alone is no longer possible
  through a widget (an application editing the buffer still can). On an
  unshaped backend (Raylib, the SDL3 debug font) a ZWJ sequence draws as
  its parts and deletes as one. The unit-counted caps
  (`WLX_TEXT_RUN_MAX_UNITS`, `WLX_EDITOR_MAX_LINE_UNITS`,
  `WLX_INPUTBOX_MULTILINE_MAX_UNITS`, `WLX_TEXT_ADVANCES_CHUNK`,
  `WLX_INPUTBOX_MASK_MAX`) count clusters. The `measure_text_advances`
  contract's unit-policy sentence is reworded; no signature, field,
  version or adapter changes. Hangul jamo composition, spacing marks,
  prepends and conjuncts stay per codepoint; the `wlx_utf8_*` helpers
  keep their codepoint meaning. (`tests/test_grapheme.c`; cluster cases
  in the editing, caret, inputbox, multiline, password, undo, geometry,
  parity, re-entrancy, word-wrap and windowed-origin suites; the editor
  perf gate reads back identical measure traffic.)
- SENTINEL.md is rewritten around the two unset rules, the literal
  defaults, the request tokens and the container exception; the
  `wollix.h` option-field comment block states the same rules in short.
- Tests: every option default macro sets each designator once, pinned by
  `tests/test_defaults_once` (built with the initializer-override warning
  promoted to an error); `tests/test_sentinel.c` pins explicit zero, unset
  inheritance, the brightness domain, the padding request token and each
  default change above.
- Tests: the enabled slider's press-to-jump, drag, release and custom-range
  mapping are pinned in `tests/test_widgets.c`; the disabled case was the
  only drag-cycle test before.
- The four companion headers (`wollix_raylib.h`, `wollix_sdl3.h`,
  `wollix_wasm.h`, `wollix_editor.h`) carry the MIT copyright notice the
  core already had.
- The repository gains `SECURITY.md`, `CODE_OF_CONDUCT.md` (Contributor
  Covenant 2.1) and issue and pull-request templates, and the README states
  the accessibility position.

### Removed
- `build.sh`, the pre-Makefile demo build script: it built 21 of the 31
  demos (20 Raylib demos plus the SDL3 demo), lacked the SDL3_ttf flags its
  own SDL3 step needed and was referenced by nothing; `make` is the build.
- `wlx_utf8_next`, a `static inline` in the implementation section that
  forwarded to `wlx_text_codepoint_next` with its arguments reordered
  (`s, pos, len` against `text, length, pos`); nothing in the core, the
  adapters or the editor called it. Code that did calls
  `wlx_text_codepoint_next(s, len, pos)`, which steps identically,
  malformed bytes included. The codepoint-stepping cases in
  `tests/test_utf8.c` now pin `wlx_text_codepoint_next` directly.
- `wlx_utf8_prev`, the backward twin of `wlx_utf8_next`: nothing in the
  core, the adapters or the editor called it, and it agreed with
  `wlx_text_codepoint_prev` only on valid UTF-8 (over a run of stray
  continuation bytes it jumped to the byte before the run). Code that
  called it calls `wlx_text_codepoint_prev(s, len, pos)`, which steps one
  byte over malformed input. Its cases now pin `wlx_text_codepoint_prev`,
  with a malformed-run case.
- `WLX_Theme.toggle.track_height`: no code read it (a toggle's track is
  as tall as its font size, and `track_to_height_ratio` sets its width),
  and its comment promised a computed default that did not exist. A theme
  that set it drops the line.
- Six storage typedefs no API takes or returns: `WLX_Commands`,
  `WLX_Cmd_Ranges`, `WLX_Layout_Stack`, `WLX_Id_Stack`,
  `WLX_Opacity_Stack` and `WLX_Scroll_Panel_Stack`. The context has kept
  those stacks in `WLX_Sub_Arena` since v0.5.0, so the typedefs described
  storage that no longer existed (`WLX_Id_Stack` still said `size_t`
  entries, where ids are 64-bit `WLX_Id`). Their API_REFERENCE sections
  go with them.

## [0.8.0] - 2026-09-12

The overlay release: draw commands and interactive widgets now carry a
layer, the topmost widget under the pointer owns the press and the
hover, and the popup family — dropdowns, tooltips, and nestable
menus — rests on that primitive. Alongside it, the input contract
grows right and middle buttons and a float wheel on both axes, Tab
traversal and a focus ring make the widget set keyboard-operable,
an I-beam appears over text, and CONTENT slots size horizontally
as well as vertically.

### Added
- **Input contract v2: mouse buttons, float wheel axes, F-keys, touch on
  the web.** `WLX_Input_State` gains right/middle button state with
  one-frame press edges (`mouse_right_down/clicked`,
  `mouse_middle_down/clicked`) and a horizontal wheel axis
  (`wheel_delta_x`); `WLX_Key_Code` gains `WLX_KEY_F1..F12` and
  `WLX_KEY_INSERT` (`WLX_KEY_COUNT` 51 -> 64). New `wlx_is_mouse_right_*` /
  `wlx_is_mouse_middle_*` helpers, and `WLX_Interaction.right_clicked`: a
  right press is owned by the previous frame's topmost candidate under the
  pointer (popup content beats the base widget it covers), fires on the
  press frame, and never blurs focus or disturbs a left press or drag. The
  editor consumes the horizontal wheel into its horizontal scroll. All
  three backends land together: Raylib reports `GetMouseWheelMoveV` raw on
  both axes and maps the new keys; SDL3 accumulates raw wheel values on
  both axes (natural-scroll direction normalized) and reads right/middle
  from the mouse-state mask; the web host moves to pointer events with
  pointer capture - a drag released outside the canvas ends cleanly
  instead of sticking, right/middle arrive via `e.button`, and
  single-finger **touch drives the published demo** (`touch-action: none`
  on the canvas; `pointercancel` releases every button). F-keys are
  recorded but left to the browser (F5/F11/F12 keep their meaning). See
  API_REFERENCE.md "WLX_Input_State" and LAYOUT_MODEL.md "Input State".
- **Keyboard focus traversal and focus ring.** Tab / Shift-Tab move a
  keyboard focus ring through the operable widgets in declaration order
  (wrapping at both ends; only the topmost open layer participates, so an
  open menu or dropdown owns the ring); Enter / Space activate the focused
  button-like widget exactly like a click; tabbing onto an inputbox or
  textarea focuses it for typing and the field never swallows Tab; the
  editor keeps Tab as indent while focused and is left with Escape, then
  Tab. While a widget holds the ring, `wlx_end` draws one accent outline
  around it (`theme->accent`; `WLX_FOCUS_RING_THICKNESS` /
  `WLX_FOCUS_RING_GAP` overridable); any pointer press drops the ring, so
  mouse-driven sessions never see it. Keyboard focus is a third identity
  beside hot and active (`wlx_focused_id()` reads it); the interaction
  flags gain `WLX_INTERACT_FOCUS_HOLD_TAB` (keep Tab while focused) and
  `WLX_INTERACT_TAB_SKIP` (never a Tab stop) for custom widgets. Closes the
  documented "Tab reserved for focus traversal" promise. See WIDGETS.md
  "Keyboard operation" and LAYOUT_MODEL.md "Keyboard Focus Traversal".
- **Mouse cursor shapes: I-beam over text.** `WLX_Backend` gains an
  optional `set_cursor(WLX_Cursor_Shape)` callback (the 22nd; `NULL`
  leaves the platform cursor alone). The core resolves the shape from the
  widget under the pointer - the same topmost-wins candidate that owns
  hover - and pushes it only on change, so adapters stay stateless. The
  inputbox, textarea, and the editor's text region (line-number gutter
  excluded) show the I-beam; everything else keeps the arrow, and a text
  selection drag keeps the I-beam after leaving the field. Wired on
  Raylib, SDL3, and the web host. New `WLX_INTERACT_TEXT_CURSOR` flag for
  custom text-like widgets. See API_REFERENCE.md "WLX_Backend" and
  LAYOUT_MODEL.md "Backend Contract".
- **Overlay layers, topmost-wins input, and the popup family.** Draw
  commands and interactive widgets now carry a layer;
  `wlx_overlay_begin/end` roots an absolutely positioned subtree on the
  next layer (nesting up to `WLX_OVERLAY_MAX_LAYERS`), replayed above
  everything below it. Input follows: the previous frame's topmost hit
  candidate under the pointer owns hover (exactly one widget reports
  `hover` per frame now) and latches the press, so popup content wins
  clicks over whatever it covers, and the wheel scrolls only the
  pointer's layer — an open popup keeps the base UI still. On top of the
  primitive: `wlx_dropdown` (closed face + below-anchored scrollable
  list), `wlx_tooltip_for` (hover-delay, pointer-anchored, draw-only —
  it can never steal input), and `wlx_menu_begin/item/end`
  (caller-triggered point-anchored menu, nestable to `WLX_MENU_STACK_MAX`; a
  `.keep_open` item — the submenu trigger, or a checkable entry — clicks
  without closing the menu; `wlx_menu_button_begin` is the button-anchored
  variant whose face toggles the menu like a dropdown and anchors the list
  below itself; `wlx_submenu_begin` opens the submenu level with no
  coordinates, anchored beside its trigger item and inheriting the
  parent's styling). All
  three close on Escape or an outside press without eating that press.
  `wlx_last_rect` returns the rect of the widget just placed - the natural
  tooltip anchor with no manual geometry.
  Frames that never leave layer 0 keep the previous flat replay path.
  See LAYOUT_MODEL.md sections 8-9, WIDGETS.md, `demos/popup.c`, and the
  dashboard's Components > Popups module.
- **CONTENT slots size horizontally: intrinsic widths.** A
  `WLX_SLOT_CONTENT` slot in a HORZ linear layout now resolves from its
  children's widths — fit-to-label buttons and auto-width columns work.
  Each widget offers its natural width (always the single-line, unwrapped
  measure): label/button measure their text plus padding and the image
  band; checkbox/toggle/radio use their glyph row; image its
  sub-rect/texture width; separator its thickness. Explicit `.width` always
  wins; sliders, inputs, the editor, scroll panels, and nested layouts
  contribute explicit widths only. The width settles one frame after
  content changes (`WLX_SLOT_CONTENT_MIN` hides the pop, as with vertical
  CONTENT), and the deferred replay corrects drawn positions on the
  measuring frame itself: command ranges carry a dx offset beside dy, so
  HORZ CONTENT has full parity with the VERT correction, scissors
  included. Intrinsic measurement runs only inside width-consuming slots,
  so existing layouts measure nothing extra. Internally the per-layout
  CONTENT state now stores the main-axis extent (heights for VERT layouts,
  widths for HORZ — previously HORZ misread heights as widths and warned
  under `WLX_DEBUG`; that diagnostic is gone). See LAYOUT_MODEL.md § Layout
  Capabilities and WIDGETS.md § Intrinsic widths.

### Fixed
- **The wrapped editor's vertical thumb no longer sticks at the track end
  while scrolling back up.** The wrapped thumb maps hard-line pseudo
  pixels, and its range ended at `line_count * line_h - band.h` - the
  bottom of an unwrapped document. A band of wrapped rows holds fewer
  hard lines than that, so in prose the range end sat many lines above
  the real bottom anchor: the thumb hit the track end early and stayed
  there while the view scrolled up through those lines (the dashboard's
  prose doc parked it for a long stretch), and a drag over the last part
  of the track jumped the same distance. The range now ends at the bottom
  anchor's pseudo scroll - the anchor that bottom-aligns the last row,
  filled backward from the document end over at most a band of lines and
  cached in the editor state (end-relative, so edits before it only shift
  it) - so the thumb reaches the track end exactly at the document end,
  leaves it on the first row back up, and a drag is continuous over the
  whole track. Unwrapped documents are unchanged: both ends coincide at
  wrap factor one. The wrapped cold frame now also counts the rows of the
  band of lines at the document end, retained thereafter; steady frames
  are unaffected (`make perf-editor` cold bounds updated).
- **Raylib dashboard and gallery text no longer renders smaller than the
  SDL3/WASM builds.** Both demos scale raylib's font size up (1.31x and
  1.15x) to match the other backends, wrapping the adapter's text
  callbacks. When the raylib adapter gained `draw_text_slice` (the core
  prefers it over `draw_text`), the shims kept wrapping only `draw_text`,
  so every text command drew at nominal size against a layout measured at
  the scaled size. Both shims now wrap the slice draw as well, and the
  `WLX_Backend` comment states that a decorating app must wrap every text
  callback the adapter installs.
- **Scrollbar thumbs no longer vanish over long content.** The thumb was
  strictly proportional to the visible share of the content, so a 30k-line
  editor document in a 20-row band drew a sub-pixel thumb - invisible and
  undraggable. Every thumb (scroll panel, multiline inputbox, editor on both
  axes) now floors at 20px, or the track when shorter, and its travel maps
  the scroll range onto the remaining track: the track end still means the
  content end, and a held thumb stays under the pointer. The dashboard's
  editor page also highlights the document picker that is actually loaded
  instead of always the sample one.
- **A clamped fixed slot could land two pixels past its max in an
  overconstrained frame.** Redistribution re-read each slot's size from the
  already snapped boundaries and snapped the rebuilt offsets again, so a
  `PIXELS` / `PERCENT` / `FILL` / `CONTENT` slot clamped to a fractional max
  entered the freeze loop a pixel over and a float sum landing on .5 added
  the second. Redistribution now starts from the exact clamped sizes and
  snaps once, so every slot lands within one pixel of its clamped size; in a
  frame whose requested sizes already exceed it, one boundary may move by a
  pixel. The fuzz suite that flaked on this (about 2.4% of seeds) now gates
  on the captured seeds first and adds one time-seeded round that prints
  its seed and slots on failure.
- **A scroll panel contributes its explicit `.width` to a `CONTENT`-sized
  parent slot.** WIDGETS.md has listed the panel as contributing "explicit
  `.width` ... only" since the two-axis CONTENT wave, but the contribution
  helper sent height alone, so a scroll panel in a horizontal CONTENT slot
  collapsed to the unmeasured floor. It now contributes `opt.width` when
  set (and nothing otherwise - the viewport rect would be circular).
- **Popups declared inside a scroll panel receive input outside the panel
  viewport.** An overlay escaped the base layer's clip for drawing, but the
  walkers that intersect "all active clips" - hover and press hit-testing,
  the candidate clip, a nested scroll panel's scissor and its restore, the
  enclosing-scissor query - iterated every base scroll panel regardless of
  layer, so a dropdown, menu or raw `wlx_overlay` declared inside a scroll
  panel could not select rows past the viewport and the dropdown's inner
  list scissor was cut at it. Each layer now has its own clip context
  (`WLX_Clip_Base`): an overlay starts a fresh one at its own rect and
  `wlx_overlay_end` restores the enclosing one; one walker
  (`wlx_enclosing_clip`) serves the five sites with unchanged base-layer
  rules. Follow-ons: popup rects are culled against the overlay's own rect
  instead of being exempt from culling, and `wlx_overlay_end` re-arms the
  enclosing clip only in immediate mode (the deferred base pass never lost
  it). Seven in-panel tests plus two stream pins.
- **Drags hold on `mouse_down`.** `WLX_INTERACT_DRAG` acquired on
  `mouse_down` but kept the drag alive only while `mouse_held` was set, so a
  host that fills `mouse_down` alone (the documented contract; `mouse_held`
  is its legacy twin) lost every drag on the frame after the
  press. The core now reads `mouse_down` for both; `mouse_held` stays in the
  struct as the documented legacy-equal field.
- **`wlx_last_rect` after a `wlx_menu_button_begin` block is the face.**
  It reported the last item row while the menu was open, so a tooltip
  anchored right after the block jumped onto an item; the menu button now
  follows the dropdown's one-widget rule and re-publishes its face at
  `wlx_menu_end` (point-anchored `wlx_menu_begin` menus are unchanged).
- **A submenu's `*open` flag no longer outlives its parent.** Chain
  dismissal marked only the menu frames on the stack at click time, so a
  parent leaf declared *before* the submenu closed the parent but left the
  submenu's caller-owned flag set - the next open showed a stale submenu,
  and both in-tree consumers carried `if (!menu_open) submenu_open =
  false;` to hide it. `wlx_submenu_begin` now clears the flag when an
  ancestor leaf was activated earlier in the frame or when the parent is
  re-opening; the workarounds are gone from `demos/popup.c` and the
  dashboard.
- **Frame-scratch pointers no longer go stale across scratch growth
  (use-after-free under ASan).** Two classes, both in the per-frame byte
  scratch arena, which is realloc-grown: (1) a layout's retained slot-size
  array was read through a pointer captured at `layout_begin` by the
  intrinsic-width gate, the VERT fixed-slot contribution override, and the
  debug layout shadow, so a sibling recording enough text (or a nested
  CONTENT layout) between begin and the read left it dangling; the array is
  now re-derived from its offset on every read (`wlx_layout_content_sizes`)
  and the pointer field is gone. (2) `wlx_end` took its per-command dy, dx
  and layer tables as three successive scratch allocations and kept the
  earlier pointers across the later allocations - on growth frames the dy
  zero-fill and the layered-dispatch reads hit freed memory; the three
  tables now share one block. Plain runs passed by allocator luck (the old
  block usually survives); an ASan build of the suite reported six
  heap-use-after-free sites on existing tests, now zero. New
  `content_sizes_survive_scratch_growth` test pins the gate on a growth
  frame.
- **Clicking outside a focused field no longer swallows the press.** A
  focused inputbox/editor holds the interaction lock (`active_id`) across
  frames and released it only when itself queried, so a press on a button
  declared earlier in the frame silently did nothing — the user had to click
  twice, and whether the first click worked depended on declaration order of
  unrelated widgets. `wlx_begin` now releases a focus-class holder when a
  fresh press lands outside the widget's recorded rect, before any widget is
  queried, so the same press activates its real target. Drag interactions
  (sliders, scrollbars) are never touched, Escape blur is unchanged, and the
  released widget still observes its `just_unfocused` edge.
- **Clipboard transports grow instead of silently truncating at 1 KB.** All
  three adapters funneled clipboard traffic through fixed 1024-byte static
  buffers, so copying or pasting more than ~15 lines silently lost data.
  The transports are now grow-and-reuse heap buffers bounded by a 16 MB soft
  cap (`WLX_RAYLIB_CLIPBOARD_MAX` / `WLX_SDL3_CLIPBOARD_MAX` /
  `WLX_WASM_CLIPBOARD_MAX`, overridable); truncation happens only at the cap
  and never splits a UTF-8 sequence. The WASM receive path grows and
  re-fetches from the host until the text provably fits. Pinned by a
  5,000-byte round-trip test through the core clipboard helpers.
- **Backend adapters no longer read one byte past text slices.** The Raylib
  slice measure, the Raylib advances walk, and the SDL3 debug-font draw
  probed `text[len]` for an existing NUL terminator to skip a copy — an
  out-of-bounds read for a slice ending exactly at the end of an allocation
  (the slice contract explicitly forbids the probe). All three paths now
  always copy through their existing stack-or-heap temp buffers; Raylib
  measure-cache hits still skip the copy entirely.
- **SDL3 caret blink and multi-click timing: frame time is now sampled once
  per frame.** `wlx_get_frame_time` returned the backend callback's value on
  every read, but the SDL3 adapter measures time since its own previous call
  — so with several reads per frame only the first saw real time: the
  inputbox caret never blinked on SDL3, and a later widget's multi-click
  clock barely advanced (slow single clicks could register as double/triple
  clicks). `wlx_begin` now takes the frame's single backend sample into
  `WLX_Context.frame_dt` and every read serves that cache; the
  `WLX_Backend.get_frame_time` contract documents the exactly-once-per-frame
  call. Behavior is now identical across Raylib, SDL3, and WASM.
- **The documented limit macros are actually overridable.**
  `WLX_MAX_SLOT_COUNT`, `WLX_CONTENT_SLOTS_MAX`, `WLX_OFFSET_STACK_LIMIT`,
  and `WLX_DA_INIT_CAP` were `#define`d unconditionally, so a user's
  pre-include definition was silently clobbered back to the default (with a
  redefinition warning); all four now sit behind `#ifndef`, matching the
  text-pipeline macros. Pinned by a new override test binary
  (`tests/test_config_override.c`) wired into `make test`.
- **size_t-overflow guards survive release builds.** The overflow checks in
  the frame sub-arena reserve/alloc paths and the layout slot-count sanity
  check were plain `assert()`s that compiled out under NDEBUG; they are now
  `WLX_HARD_ASSERT`, so a wrapped size aborts with a `wollix fatal:` message
  instead of silently writing out of bounds. Pinned by two new NDEBUG death
  tests. The unused `wlx_da_reserve` / `wlx_da_append` macros were removed
  (`WLX_DA_INIT_CAP` stays).

### Changed
- **Intrinsic widths of image buttons without an explicit `.image_size`
  follow the face.** In a `CONTENT`-sized slot, a label/button with a
  texture and no `.image_size` used to contribute the raw texture width;
  the face, however, reserves the auto band (`font_size * 1.5`) when text
  is present - so a small icon under-reserved and a large texture
  over-widened the slot. The intrinsic now reports the same band the face
  draws; image-only faces still contribute the texture (sub-rect) width,
  and explicit `.image_size` callers are unchanged.
- **Keyboard activation now admits the keyboard-focused widget.**
  `WLX_INTERACT_KEYBOARD` previously fired on Space/Enter only while the
  widget was hovered; it now fires when the widget is hovered **or** holds
  the Tab focus ring. The hover path is unchanged, so existing code keeps
  working; a widget that was never Tab-focused behaves exactly as before.
- **Wheel values are unquantized float detents on every backend.**
  `wheel_delta` (and the new `wheel_delta_x`) carry `1.0` per notch with
  trackpad fractions preserved. Raylib previously routed the wheel through
  an encoder-bounce debounce that suppressed single-frame direction
  reversals - it also ate legitimate fast reversals and is gone; SDL3 and
  the web host previously quantized every event to +-1 and now pass raw
  values (the web host converts `deltaMode` pixels/lines to detents at
  100 px and 3 lines per detent). Scroll speed is unchanged per detent, so
  clicky wheels feel the same; trackpads scroll smoothly instead of in
  notches, and rapid reversals are no longer dropped.
- **`WLX_Input_State` grew (208 -> 252 bytes; `WLX_KEY_COUNT` 51 -> 64).**
  Append-only, so every pre-existing field keeps its meaning and the
  offsets before `keys_pressed` are unchanged; but the key arrays are
  larger, so anything after `keys_down` moves. Hosts that write the struct
  by byte offset must use the new layout - in-tree that is the WASM host,
  whose `wollix_wasm.h` static-asserts fail the build on a mismatch.
  Recompiled C callers need no changes.
- **Overlapping widgets: topmost now wins the press and the hover.**
  Previously the first widget to query an overlapping rect captured the
  press and every overlapping widget reported `hover` at once
  (first-writer capture). With ownership arbitration the visually topmost
  candidate — highest layer, then latest query — is the single owner.
  Non-overlapping layouts behave identically; code that relied on an
  underneath widget receiving the press must move that widget to a higher
  layer (or reorder it). Activation timing is unchanged for static
  geometry; a widget appearing for the first time can activate one frame
  after it appears. Interactive containers (`.interact` on a layout) are
  covered by the same rule: a `CLICK` container no longer swallows the
  press of a button declared inside it - the child (the innermost query)
  owns the press and the container reports `clicked` only on its own
  non-interactive area (the 0.7.0 "non-interactive children only" scoping
  is lifted; LAYOUT_MODEL.md / API_REFERENCE.md updated).

### Internal
- The test runner is leak-clean and the sanitizer gate runs: every test
  that initializes a context destroys it, the WASM pool tests release
  their blocks, and `make test-asan` builds the runner under ASan + UBSan
  and runs it with leak detection on. CI's sanitizer job calls that target
  and the warnings-as-errors job overrides `BASE_CFLAGS`; both jobs had
  passed `CFLAGS=`, which the test binaries never read, so neither had run
  with the flags it named.
- The WASM clipboard transport is unit-tested: `tests/test_wasm_clipboard.c`
  defines the two clipboard imports as a host stand-in (the JS back-off
  rule) and pins the first fetch, the 3-byte back-off window, the geometric
  grow, the soft cap on a UTF-8 boundary, buffer reuse, the empty host and
  `clipboard_set`'s slice; `WLX_WASM_CLIPBOARD_MAX` is overridden to 12,000
  bytes in the runner so every path is reachable with kilobyte texts.
- Consistency batch, core header and docs: the five headers' comments and
  string literals are ASCII again (theme section rules, three em dashes,
  the wasm banner); the heights -> measures rename leftovers are gone
  (`slot_measures_off`, the debug validator's measure source, the parent
  contribution comment); the `WLX_INTERACT_KEYBOARD` comment (header and
  API_REFERENCE.md) states the actual rule (Space/Enter while hot or
  keyboard-focused); the `right_press_owner` comment says when it is read;
  WIDGETS.md names the gradient call the Raylib adapter makes
  (`DrawRectangleGradientEx`). The tooltip's default delay / padding and
  flip gaps are named constants, the two doubling growers share
  `WLX_GROW_INIT_CAP`, the candidate grower carries the same overflow
  hard-assert as its siblings, a static assert pins
  `WLX_OVERLAY_MAX_LAYERS` to the byte-wide replay layer tag (an override
  above 255 is now a build error instead of a silent wrap), the tooltip
  reads frame time through `wlx_get_frame_time`, and the unused
  `WLX_TODO` macro is removed.
- Consistency batch, adapters: every file-scope global in the three
  adapters carries the `g_` prefix (`g_wlx_sdl3_text_cache`,
  `g_wlx_sdl3_font_variants`, `g_wlx_wasm_clipboard_buf` / `_cap`; all
  file-local), `wollix_sdl3.h` is free of trailing whitespace and its
  eviction note is four lines, `wollix_raylib.h`'s cache comments state
  the 2048-default slot arithmetic and its font shim follows the backend
  factory like SDL3's, `WLX_WASM_POOL_MIN_ORDER` / `_MAX_ORDER` are
  `#ifndef`-guarded knobs (API_REFERENCE.md says so), and the SDL3
  override examples in API_REFERENCE.md show the defaults.
- Idiom sweep, draw / input / text: the sub-pixel outline rule
  (`wlx_outline_subpixel`, shared by the rect outlines and the focus ring),
  the wheel consume body (`wlx_wheel_consume_axis`; the scroll panel's
  hand-rolled consume now calls `wlx_wheel_consume`), the pointer-on-layer
  gate (`wlx_pointer_on_current_layer`, formerly `wlx_wheel_on_current_layer`;
  the tooltip's inline copy calls it), the reference line-height probe
  (`wlx_text_line_height`, four sites including the editor), the viewport
  clip of the interaction query (`wlx_interaction_clip_rect`: one clip walk
  per query instead of two, and the focus-ring rect uses it), the glyph-row
  block width (`wlx_glyph_row_block_w`, intrinsic and draw paths) and the
  multi-click clock tick (`wlx_text_edit_tick_click_clock`, inputbox and
  editor) each exist once. Pure moves; `test_core_utils.c` gains direct
  tests for the pure helpers and `test_disabled_state.c` pins that disabled
  hover stays viewport-clipped. Layout axis and slot: `wlx_layout_is_horz`
  / `wlx_layout_is_vert` / `wlx_layout_main_extent` replace the repeated
  "linear and HORZ / VERT" tests and main-extent selects in the layout core
  and the debug shadow, and `wlx_layout_slot_is_content` answers the
  CONTENT-slot question for both the intrinsic-width gate and the debug
  validator (same bounds, one definition).
- Intrinsic-width prologues share one padding macro and measure through
  the perf hook. `WLX_INTRINSIC_PAD_LR(ctx, opt)` replaces the five-field
  `wlx_intrinsic_pad_lr` spread at the seven widget sites;
  `wlx_intrinsic_text_width` now routes through `wlx_measure_text_slice`
  (so intrinsic traffic shows up in the text-measure perf counter) and the
  image / glyph-row intrinsics take an explicit length, so each widget in
  a CONTENT slot runs one `strlen` instead of two. The tooltip measures
  its text with `wlx_measure_text_slice` directly instead of borrowing the
  intrinsic helper (also one `strlen`), and the toggle's track-ratio
  fallback is the named `WLX_TOGGLE_TRACK_RATIO_FALLBACK`. No behavior
  change; intrinsic values and measure traffic are unchanged (the
  per-widget measure style stays measure-only).
- One backend perf scaffold. The three adapters' byte-equivalent perf
  machinery (an identical 22-field frame prefix, the begin/end/inc/timing
  helper set, and the per-callback `#ifdef WLX_PERF` timing sandwich at
  45+ sites) now builds on core-defined pieces:
  `WLX_PERF_BACKEND_COMMON_FIELDS`, `WLX_Perf_Backend_Clock` with
  `wlx_perf_backend_*` helpers (pinned by clock unit tests under
  `make perf-test`), and `WLX_PERF_SCOPE_BEGIN/END` macros that are no-ops
  without `WLX_PERF` - and that turn a timing scope opened but never
  closed (the dropped-`time_end` bug class) into a compile-time warning.
  Adapters keep their frame extras, their timestamp source and thin typed
  wrappers; every frame field name is unchanged, so
  `demos/gallery_perf.h` compiles without edits. ~290 lines lighter
  across the three adapters; the bare-WASM perf state gains the `g_`
  prefix its siblings use. No behavior change.
- Key and cursor maps carry compile-time completeness tripwires. The Raylib
  key map flips to WLX -> platform (`wlx_raylib_key_for`, reading side by
  side with SDL3's table) as a switch with no `default`, and the build now
  runs with `-Werror=switch`, so a `WLX_Key_Code` added without a mapping
  fails the build; the per-frame scan drops from 350 platform codes to
  `WLX_KEY_COUNT`. Each adapter's `set_cursor` carries a
  `_Static_assert(WLX_CURSOR_COUNT == 2, ...)` (the WASM one points at the
  JS host's map). SDL3 and the web host no longer split a UTF-8 sequence
  at the 31-byte `text_input` cap (a codepoint that does not fit is
  dropped whole; Raylib already appended per codepoint). API_REFERENCE
  gains the per-adapter optional-callback capability table.
- Three shared utilities hoisted into the core: `wlx_buf_reserve` (the
  grow-and-reuse flat buffer the Raylib and SDL3 clipboard transports and
  the test mock each re-rolled verbatim, now with the house overflow
  guard), `wlx_utf8_floor` (the continuation-byte back-off loop, five
  sites across the core and adapters; bounded back-offs keep their own
  loops), and `wlx_hash_fnv1a64` (the FNV-1a 64 both measurement caches
  defined locally). The bare-WASM clipboard's first fetch now honors a
  `WLX_WASM_CLIPBOARD_MAX` override smaller than its 4096-byte seed. New
  `tests/test_core_utils.c` pins all three helpers directly. No behavior
  change.
- Adapters copy slices through the core's `WLX_CStr_Tmp`. The Raylib slice
  measure, the Raylib advances walk and the SDL3 debug-font slice draw each
  hand-rolled the stack-or-heap NUL-copy discipline (three different stack
  caps); all three now use the core helper, and Raylib wires a
  `draw_text_slice` built on it - the `WLX_Backend` "all in-tree backends
  implement the slice pair" note is now true (the copy simply moved from
  the core fallback into the adapter). No behavior change.
- Typing-focus release and blur each exist once.
  `wlx_interaction_release_focus_holder` serves both frame-begin release
  sites (press outside the holder, Tab away) and now clears the holder's
  Tab claim in both - previously the press-outside path left
  `active_consumes_tab` stale-true until some widget re-acquired
  `active_id`, harmless only because the Tab gate also checks the holder;
  a new test pins that the claim never outlives the holder.
  `wlx_interaction_blur` serves the three blur edges (bootstrap outside
  press, Enter, Escape) in `wlx_interaction_handle_focus`.
- `wlx_begin` is a sequencer again. The frame-begin arbitration that had
  grown inside it (owner / cursor walk, cursor push, hover rule, left and
  right press latches, ring clears, Tab traversal) moved to
  `wlx_frame_arbitrate` as a pure move, and the Tab ring's next stop is one
  function, `wlx_focus_next_stop` (two linear passes, `size_t` indices -
  the old three-pass modular walk with `long` indices is gone), pinned by
  six direct unit tests on hand-built candidate lists. No behavior change.
- Menu frames embed their resolved `WLX_Menu_Opt`. `WLX_Menu_Frame` (one open
  menu body) now holds `style`, `rect` and `row_cursor` instead of mirroring
  thirteen styling fields by hand; `wlx_menu_frame_push` takes the anchor
  point and the style, computes the panel rect itself and copies the opt by
  assignment, the submenu inherits from `parent->style`, and the three
  closed-menu early-outs share `wlx_menu_closed`. The context's menu stack
  is heap-backed (`WLX_MENU_STACK_MAX` entries, allocated on the first menu
  open, never reallocated, freed in `wlx_context_destroy`) so the frame can
  be defined with the menu implementation; `sizeof(WLX_Context)` shrinks by
  the former inline stack. No behavior change.
- One button face. `wlx_button`, the dropdown face and the menu-button face
  draw through a single `wlx_button_face` (frame, query, hover tint,
  per-side border, box, content) over an already-resolved `WLX_Button_Opt`;
  the popups build that opt with new per-field-group copy initializers
  (`WLX_*_COPY(src)`, kept beside each group's `_FIELDS` / `_DEFAULTS`).
  Popup rows, overlay chrome and the outside-press test share helpers
  (`wlx_popup_row_opt`, `wlx_overlay_chrome_opt`,
  `wlx_popup_outside_press`), the dropdown's list styling is a
  `WLX_Menu_Opt` view like the menu button's, and the three popup magic
  numbers are named (`WLX_POPUP_ROW_HEIGHT_PAD`, `WLX_MENU_DEFAULT_WIDTH`,
  `WLX_MENU_ITEM_PADDING`). Two stream-equality tests pin "dropdown /
  menu-button face == button face". No behavior change.
- Docs aligned with the landed contracts: LAYOUT_MODEL.md / API_REFERENCE.md
  describe interactive containers under topmost-wins (a child button wins
  the press), the Raylib input section
  no longer claims wheel debouncing, README and the header preamble list the
  popup family / input v2 / focus traversal / cursor callback, the preamble
  LIMITS block lists every overridable cap, WIDGETS.md tables gain the
  dropdown and menu-button intrinsic-width rows and `id` fields, and
  API_REFERENCE gains a "Backend - WASM" section and documents the three
  `WLX_*_CLIPBOARD_MAX` caps. `demos/gallery_wasm.c` (orphan: the WASM
  gallery builds from `gallery.c`) is removed.
- SDL3 adapter: `wlx_sdl3_measure_text`'s debug-font `len == 0` path ends
  its `WLX_PERF` timer before returning (the started sample was dropped).
- `wlx_menu_item`, `wlx_menu_end` and `wlx_submenu_begin` guard an empty
  menu stack with `WLX_HARD_ASSERT` (release-surviving) instead of a plain
  `assert`; `menu_stack[-1]` overlays the candidate buffers, so the old
  guard let an unmatched `wlx_menu_end` corrupt memory in `NDEBUG` builds.
  `test_hard_assert` gains the death case.
- CI now runs on the `dev` working branch (push and pull_request), and a new
  `perf-gate` job runs the editor measure-traffic gate (`make perf-editor`)
  and the `WLX_PERF` test build (`make perf-test`) on every push.
- Docs: the README compile line and a new "Compiler flags" preamble section
  in `wollix.h` document the required initializer-override warning
  suppressions (`-Wno-initializer-overrides` on clang, `-Wno-override-init`
  on gcc with `-Wextra`); the README toggle description no longer claims
  "animated" styling (no motion system exists); `CONTRIBUTING.md` states the
  pre-1.0 contribution policy (issues welcome, PRs after 1.0).

## [0.7.0] - 2026-08-10

The editor release: a new windowed text-editor widget shipping as the
`wollix_editor.h` companion header, a full inputbox editing overhaul
(selection, clipboard, multiline), and a retained text-geometry layer
that drops steady-frame measure traffic to zero.

### Added
- **`wlx_editor` — windowed text editor widget (`wollix_editor.h`).** A
  non-wrapping editor over a caller-owned flat buffer
  (`wlx_editor(ctx, label, buffer, cap, &length, ...)`): only the visible
  window of lines is measured and drawn, so frame cost is O(viewport) up
  to the 10 MB / 1,000,000-line envelope. Context-owned per-widget line
  index, `(first_line, y_frac)` scroll anchor, exact vertical scrollbar,
  horizontal bar + Shift+wheel, caret-follow on both axes, the full
  caret/selection/editing vocabulary (PageUp/PageDown, Ctrl/Cmd+Home/End,
  literal Tab with tab-stop expansion via `.tab_columns`), an optional
  line-number gutter, and `.read_only`. Per-line geometry budget
  `WLX_EDITOR_MAX_LINE_UNITS` (default 1024). New demo `demos/editor.c`.
- **`wlx_editor` wrapped mode (`.wrap`).** Opt-in per widget: hard lines
  break into band-wide rows at the same envelope with no O(document)
  measure work — anchor-relative row geometry (no stored row count),
  row-based caret/selection/hit-testing with a sticky column, a
  structural bottom clamp, and a vertical thumb that maps hard lines.
  Runtime-toggleable; byte-offset caret and selection survive switches.
- **Retained editor line geometry.** Each touched line's measured unit
  advances live in a context-owned, LRU-bounded per-id store: idle and
  post-scroll frames issue zero line measures, typing re-measures only
  the edited line; eviction costs traffic, never geometry. Benches:
  Raylib no-wrap idle 172 -> 6 ms, SDL3 horizontally-scrolled steady
  state 1111 -> 8 ms per frame.
- **`measure_text_advances` backend primitive.** Optional `WLX_Backend`
  callback fills one run's cumulative advances at core-supplied unit
  ends in chunked requests (`WLX_TEXT_ADVANCES_CHUNK`, default 256), so
  a retained line's geometry costs O(line) backend work; the per-unit
  measuring walk stays the parity-tested fallback. All three adapters
  implement it (SDL3 needs SDL_ttf >= 3.3.0). Measured: prose cold build
  3,821 -> 21 measure calls, typing frames Raylib ~21 -> ~7 ms and
  SDL3 ~30 -> ~4 ms.
- **Windowed horizontal origin: giant single-line documents are editable
  end-to-end.** In no-wrap mode line geometry re-enters a line at a
  measure origin near the view once the unit budget cannot reach it from
  the line start — the budget is a per-window cap, not a reach limit.
  END on a 300 KB single-line document reaches the true end (~2.46M px,
  previously frozen at ~7.4K px) and per-frame cost is independent of
  scroll depth (asserted by the perf gate). Far jumps onto unmeasured
  content estimate the origin's x from the measured average advance — a
  documented x-space approximation; byte offsets stay exact. New suite:
  `tests/test_editor_windowed_origin.c`.
- **Editor measure-traffic perf gate.** `make perf-editor` counts backend
  measure calls and bytes per frame class (cold, idle, scroll, typing,
  END on a giant line) through a deterministic counting backend, bounded
  at recorded baselines +15%, so traffic regressions trip exactly even
  on a loaded machine.
- **Multiline input (`.multiline` / `wlx_textarea`).** Enter inserts
  `\n` and keeps focus; UP/DOWN cross hard and wrapped visual lines with
  a sticky column; content taller than the field scrolls internally with
  caret-follow, wheel capture, a draggable scrollbar
  (`.show_scrollbar`), and drag-select auto-scroll. Composes with
  `.password` (forces multiline off) and `.read_only`. Own budgets:
  `WLX_INPUTBOX_MULTILINE_MAX_UNITS` / `_MAX_LINES`.
- **Inputbox text-editing overhaul** (all UTF-8 codepoint safe): forward
  DELETE, held-key auto-repeat, Ctrl/Alt word motion, HOME/END on the
  visual line, full mouse selection (click/drag, double-click word,
  triple-click all, SHIFT+click), selection highlight
  (`selection_color`), clipboard command+C/X/V/A, `.password` (masked
  render, copy/cut suppressed), and `.read_only`.
- **Core input + focus contract extension (all three backends).** New
  keycodes `WLX_KEY_DELETE/HOME/END/PAGE_UP/PAGE_DOWN`;
  `keys_repeated[]` (OS auto-repeat) and a `modifiers` bitfield with
  `wlx_is_key_actuated` / `wlx_mod_down` / `wlx_mod_command_down`; new
  `WLX_INTERACT_FOCUS_HOLD_ENTER` flag; Escape blurs any focused field;
  keyboard activation is gated while another widget owns `active_id`.
- **Clipboard transport.** Optional `WLX_Backend.clipboard_get/set`
  hooks (NULL = safe no-op) wired for Raylib, SDL3, and bare WASM
  (best-effort cached), plus public `wlx_clipboard_set_text` /
  `wlx_clipboard_get_copy` with UTF-8-boundary truncation.
- **Docs: `docs/EDITOR_MODEL.md` and `docs/TEXT_PIPELINE_MAP.md`.** The
  editor's windowed-text model split out of LINE_RUN_MODEL.md (which
  stays canonical for the shared pipeline), plus a code map of the text
  pipeline with a glossary, comment conventions, and mermaid diagrams.

### Changed
- **`wlx_editor` moves to the companion header `wollix_editor.h`.**
  Migration: add `#include "wollix_editor.h"` after `wollix.h` in every
  TU that uses `wlx_editor`; it expands under the same
  `WOLLIX_IMPLEMENTATION`, and everything else is source-compatible.
  `wlx_inputbox` / `wlx_textarea` and the text pipeline stay in the core.
- **Raylib default bitmap font renders with natural inter-glyph
  spacing.** The adapter derives an effective spacing for
  `WLX_FONT_DEFAULT` (whose glyphs store no advances):
  `font_size / baseSize`, min 1 px, added to `style.spacing` — so
  `spacing = 0` means natural backend spacing at every size instead of
  edge-to-edge glyphs. Loaded fonts are unchanged.
- **One text-edit key vocabulary and one selection-highlight loop for
  the inputbox and the editor.** The inputbox gains Ctrl/Alt word
  deletes; sticky-column invalidation is on-change-only everywhere; both
  widgets draw selections through the tab-aware prefix-difference
  measure (sub-pixel span shifts possible on shaping backends). Password
  fields keep the hard copy/cut gate, pinned by a negative test.
- **Tab-heavy editor documents stop re-measuring tab segments every
  frame.** The window draw replays tab presence and segment x positions
  from retained line geometry when an entry covers the drawn record;
  uncovered records keep the byte-scan-and-measure path.
- **Editor perf gate: relative edit-frame envelope.** The worst-case
  edit check bounds against an in-process raw byte-work floor (one
  full-buffer memmove + one newline scan) instead of an absolute
  wall-clock bound, so it holds on loaded machines; a loose 50 ms
  absolute backstop remains.

### Removed
- **The v0.6 deprecated field aliases.** As announced in the v0.6.0 notes
  (aliases kept for one minor version), the anonymous-union aliases are
  gone: `wlx_widget` / `wlx_separator` `.color` (use `.back_color`) and
  `wlx_slider` `.show_label` (use `.show_value`). Initializers still
  using the old names now fail to compile; rename the field.

### Fixed
- **End-of-line caret on long no-wrap lines was unreachable.** The
  horizontal scroll limit clamped short of the caret margin, so the
  caret at the end of any over-wide line was culled one frame after
  typing stopped. `wlx_editor_h_extent` now reserves the margin, shared
  by the scroll limit and both thumb-range computations.
- **Dashboard/gallery Raylib caret drift after typing.** The demos'
  font-size-scaling text shims did not wrap the new
  `measure_text_advances`, so retained geometry used nominal sizes while
  text drew scaled. The shims scale it now, and the `WLX_Backend`
  contract documents that decorated backends must wrap all four text
  callbacks together.
- **Column-0 caret no longer clips, vanishes, or jumps to the row end.**
  The wrapped caret measured an empty prefix that SDL_ttf's "length 0
  means NUL-terminated" convention turned into a whole-row width;
  zero-length slices now measure empty and column 0 short-circuits. The
  shared caret draw clamps the caret body inside the clip on every
  backend, and SDL3 `draw_line` now honors `thick` for axis-aligned
  lines (carets, dividers).
- **Far-jump origin gap probe capped at four unit budgets.** A single
  jump deep into a giant line walked the entire unmeasured gap counting
  units; past the cap the estimate goes byte-proportional, inside the
  documented x-space approximation class.
- **Editor caret-follow fires on anchor-only keyboard changes** (e.g.
  select-all with the caret parked offscreen).
- **Editor label honors the vertical component of `.align`** (was
  hardcoded top-left).
- **Editor horizontal scrollbar releases the max-seen width when the
  widest line is deleted**, re-growing it from the visible window on
  every index rebuild instead of staying inflated forever.

### Internal
- Memory-write entry guards stay active in release (NDEBUG) builds:
  `WLX_HARD_ASSERT` on the editor/inputbox buffer contracts and size_t
  overflow guards on scratch and store growth multiplies.
- Wrapped-mode frames run 2.5-4x faster on heavily wrapped documents
  (frame-local row-count memo; tab precheck hoisted out of the build
  loop's prefix measures), and wrapped row counts answer directly from
  complete retained entries, skipping the streaming recount.
- UTF-8 stepping consolidated on `wlx_text_unit_next` (malformed bytes
  as one-byte units, pinned by tests) and tab stops on
  `wlx_tab_stop_next`; the inputbox and editor share one key handler,
  mouse-gesture driver, thumb-drag gesture, and caret/thumb draw
  helpers; both frame functions decomposed into named phase helpers
  (editor 807 -> 249 lines, inputbox 464 -> 116), behavior-identical.
- Consistency batches V06/V07: shared text-widget constants carry the
  neutral `WLX_TEXT_*` prefix, the retained-geometry store renamed to
  the `wlx_text_geom_*` family with its policy constants named, dead
  constants and typos swept.
- `WLX_SDL3_TEXT_CACHE_CAP` stays 4096, now with a permanent sizing
  rationale (must hold one frame's distinct measured strings; 1024
  thrashed the LRU into 5x slower frames).
- The inputbox builds its line records once per frame into a shared
  scratch (previously 2-5 rebuilds), and the wrap-mode scrollbar-width
  decision predicts from last frame's visibility, saving a second build
  per steadily overflowing frame.

## [0.6.0] - 2026-06-28

### Changed
- **Design-system docs renamed and re-scoped.** `docs/DESIGN_SYSTEM.md` is now
  the canonical design reference: the core `WLX_Theme` contract folded in as a
  foundational section ahead of the "Mechanical Glass" showcase token model and
  recipes (the content formerly in `docs/DASHBOARD_DESIGN_SYSTEM.md`, now
  retired). The gallery's application-local layer (`Gallery_Semantic_Theme`,
  `Gallery_Semantic_Spacing`, Brand) moved to `docs/GALLERY_DESIGN_SYSTEM.md`.
- **Dashboard is the primary demo across build and docs.** `make` / `make all`
  now also build `demos/dashboard/dashboard`; the README leads with a dashboard
  screenshot linked to the live demo and presents the gallery as a clearly
  labeled secondary demo.

### Internal
- CI builds the dashboard (raylib + perf) and `dashboard_sdl3` + `gallery_sdl3`,
  and a new `build-wasm` job compiles the published site via `make pages-site`.
- **GitHub Pages now publishes both showcases.** A new `make pages-site` target
  assembles the dashboard at the site root and nests the gallery under
  `dist/wasm-demo/gallery/`, so the live URLs are the dashboard at
  `https://dberzins.github.io/wollix/` and the gallery at
  `https://dberzins.github.io/wollix/gallery/`. The Pages workflow auto-deploys
  this tree on path-filtered pushes to `main` while keeping the manual
  `workflow_dispatch` run.

### Changed (Breaking) — v0.6 coordinated API group (V05 R9b)

One release, four changes. Renamed fields keep a deprecated alias of the same
storage (an anonymous-union member) for **one minor version after 0.6**, so
existing designated initializers compile unchanged; migrate before 0.7.

- **`wlx_widget` / `wlx_separator`: `.color` -> `.back_color`.** The fill
  field now matches every other widget. Migration: rename the initializer;
  `.color` still compiles via the deprecated alias.
- **`wlx_slider`: `.show_label` -> `.show_value`.** The field always toggled
  the numeric value readout, never the label text; the name now says so.
  Migration: rename the initializer; `.show_label` still compiles via the
  deprecated alias.
- **`wlx_panel`: `border_width` unset sentinel is `-1` + theme inheritance.**
  An unset panel border now inherits `theme->border_width` (and a `{0}`
  `border_color` inherits `theme->border`), matching widget resolution -
  previously a panel co## [uld never inherit the theme border. All bundled theme
  presets ship `border_width = 0`, so default rendering is unchanged with
  stock themes; under a custom theme with a non-zero `border_width`, panels
  that relied on default-no-border must now pass an explicit
  `.border_width = 0`.
- **`wlx_inputbox` returns *changed*, not *focused*.** The return value is now
  "the buffer text was mutated this frame" (insert or delete; cursor-only
  movement does not count), which is what callers almost always want. Focus
  state - the old return value - is available through the new
  `.out_focused = &flag` out-param. Migration:
  `bool focused = wlx_inputbox(...)` becomes
  `bool focused; wlx_inputbox(..., .out_focused = &focused)`.

### Added
- **Interactive containers (`interact` / `interact_out`).** Container begin opts
  (`WLX_Layout_Opt`, grids, and `WLX_Panel_Opt` via `WLX_CONTAINER_DECOR_FIELDS`)
  gain `uint32_t interact` (a `WLX_Interact_Flags` mask; `0` = non-interactive,
  the default and zero-overhead) and `WLX_Interaction *interact_out` (optional).
  When `interact != 0`, `wlx_layout_begin` resolves the interaction on the
  container rect (folding in the container's scope id) **before** recording its
  chrome, writes the raw `WLX_Interaction` through `interact_out`, and applies
  hover-variant colors with replace semantics: new `hover_back_color`,
  `hover_border_color`, and `hover_border_color_top/right/bottom/left` twins each
  replace their base color while hovered (a `{0}` twin keeps the base). Color-only
  - there is no hover-variant width/gradient/shadow/glow; an *appearing* border is
  a constant width with a transparent base color toggled to an accent twin.
  Supported flags are `HOVER`, `CLICK`, `KEYBOARD` (`FOCUS`/`DRAG` are unsupported
  on containers; the auto-counted begins lack a stable call-site id and do not
  support `interact`). A `CLICK` container is queried before its children and
  captures the press first (first-writer), so keep interactive containers to
  composite regions of non-interactive content. Existing containers are bit-for-bit
  unchanged (`interact = 0`). Covered by `tests/test_interactive_container.c`. See
  `docs/LAYOUT_MODEL.md` § Interactive containers.
- **List clipper for virtualized rows, plus opt-in offscreen command culling.**
  `wlx_list_clipper_begin` / `wlx_list_clipper_end` (with helpers
  `wlx_list_clipper_height` and `wlx_list_clipper_item_height`) build only the
  rows of a long list that fall within the enclosing scroll panel's viewport,
  reserving the off-screen extent with empty spacers so the scrollbar stays
  correct. Fixed pitch or variable heights (a prefix-sum `item_offsets` array) are
  both supported, plus an `overscan` band. New `wlx_get_scroll_panel_offset`
  exposes the innermost panel's scroll offset to pair with
  `wlx_get_scroll_panel_viewport`. Rows outside the returned `[first, last)` are
  not produced (no ids, interactions, or persistent state that frame) - keep
  stateful or interactive widgets out of virtualized rows, or widen the range with
  `overscan`. Separately, `wlx_set_cull_offscreen(ctx, true)` (default off) makes
  the deferred recorder skip rect-bounded draw commands (rect, rect-lines, rounded
  fill/lines, vertical gradient, texture) that lie fully outside the active clip,
  trimming command-buffer size and backend replay; output is unchanged because
  only provably-invisible commands drop, and immediate mode is unaffected. Covered
  by `tests/test_list_clipper.c` and `tests/test_offscreen_cull.c`. See
  `docs/WIDGETS.md` and `docs/API_REFERENCE.md`.
- **Per-corner rounding (`rounded_corners`):** a new `int rounded_corners`
  decoration field on every bordered widget and container (`WLX_BORDER_FIELDS` /
  `WLX_CONTAINER_DECOR_FIELDS`, default `0`) selects **which** corners use the
  resolved `corner_radius` / `roundness`. It is a `WLX_Corner` bitmask
  (`WLX_CORNER_TOP_LEFT` ... `WLX_CORNER_BOTTOM_LEFT`) with the convenience masks
  `WLX_CORNERS_ALL` / `_TOP` / `_BOTTOM` / `_LEFT` / `_RIGHT`; `0` (unset) is
  treated as all four corners, so existing output is byte-for-byte unchanged.
  Corners absent from the mask are squared off by overdrawing their corner box
  with the fill color (no command-buffer or backend change). It applies to the
  **solid fill only** - gradient fills and rounded borders stay uniform; use a
  per-side straight border for an edge accent on a squared corner. Honored on the
  shared decor path (containers, grids, panels, scroll panels, and the chrome of
  `widget` / `label` / `button` / `inputbox`); the widget primitives that draw
  their own rounded shapes accept but ignore it. Covered by
  `tests/test_corner_radius.c`. See `docs/WIDGETS.md` § Per-corner rounding.
- **Scroll panel transparent background:** `WLX_Scroll_Panel_Opt` gains
  `bool transparent_background` (default `false`). When `true`, the panel draws no
  fill so the container behind it shows through - distinct from `back_color = {0}`,
  which resolves to the theme background. Existing panels are unchanged.
- **`wlx_button` per-call hover override:** `WLX_Button_Opt` gains
  `hover_brightness` (default `WLX_FLOAT_UNSET` -> `theme->hover_brightness`) and
  `hover_back_color` (default `{0}`), mirroring `wlx_toggle` / `wlx_radio` /
  `wlx_slider`. A non-zero `hover_back_color` replaces the fill while hovered;
  otherwise the brightness path applies. Inert by default, so existing buttons
  render unchanged.
- **`wlx_inputbox`: inner icon support.** `WLX_Inputbox_Opt` gains the
  image-capable fields (`texture`, `texture_src`, `texture_tint`,
  `image_placement`, `image_size`, `image_text_gap`) so a leading (`LEFT`,
  default) or trailing (`RIGHT`) icon renders **inside** the field frame instead
  of as a detached sibling widget. The icon is centered vertically independent of
  `align`, and the reserved band insets the text and caret so they never overlap
  the glyph. A zero `texture` keeps the field text-only with byte-identical
  geometry, so existing call sites are unaffected. The dashboard top-bar search
  now uses this to put the magnifier glyph inside the box (via a new
  `dashboard_icon_inputbox` demo helper).
- **Dashboard showcase ("Mechanical Glass") -- the canonical cross-backend
  demo:** `demos/dashboard/` is a single-translation-unit, demo-local
  dashboard that builds and runs on raylib, SDL3, and bare WASM. A shared top bar
  and sidebar route between distinct, persistent views -- Overview, Tokens,
  Components, Layouts, Theme Lab -- through a dashboard-local section dispatch
  table. The Overview shows library-honest metrics (backend FPS, and in a
  `WLX_PERF` build the draw-call count and wollix arena memory, plus desktop
  process RSS where measurable), and reference links open real repository/doc
  URLs through a per-backend open-URL hook (raylib `OpenURL`, SDL3 `SDL_OpenURL`,
  a `window.open` shim on WASM). Tokens/Components/Layouts/Theme Lab demonstrate
  the full public widget and layout surface (label, button, checkbox, toggle,
  radio, slider, progress, input, image, widget; linear/grid/flex/auto layout,
  opacity stack, ID stack, borders, scroll panel; tokens, theme presets, and a
  component-state matrix). The core (`wollix.h`) and backend headers are
  unchanged; the only host addition is an additive `window.open` shim in
  `web/wollix_wasm.js`. `make dashboard` / `dashboard_sdl3` / `dashboard_perf`
  build the desktop binaries. See `docs/DESIGN_SYSTEM.md`.
- **API hygiene, additive (V05 R9a):**
  - `WLX_SCROLL_AUTO_HEIGHT` names the `-1` auto-height sentinel for
    `wlx_scroll_panel_begin`; all in-tree call sites converted.
  - `wlx_rect_contains(WLX_Rect, float, float)` is the new canonical
    float-precision point-in-rect query; `wlx_point_in_rect` remains as an
    int-based shim, and internal hit tests now route through the new query.
  - `WLX_Panel_Opt` now embeds the full container decor set
    (`WLX_CONTAINER_DECOR_FIELDS` + `WLX_SLOT_DECOR_FIELDS`): panels gain
    `rounded_segments`, shadow/glow/gradient, and per-slot decor, forwarded to
    the panel body layout. All new knobs default to off; existing panels
    render unchanged (panel `border_width` keeps its 0-as-unset convention).
  - `wlx_split_next` now goes through `wlx_default_split_next_opt`, aligning
    it with the default-opt pattern.
  - `WLX_SHORT_NAMES` gains `image`, `slot_style`, `grid_cell_style`,
    `push_id`/`pop_id`, `push_opacity`/`pop_opacity`.
  - Docs: a "Widget Return Semantics" table in API_REFERENCE.md (clicked vs
    changed vs focused), and the unset-sentinel rule is written down next to
    `WLX_FLOAT_UNSET` in the header.
- **`WLX_HARD_ASSERT` - memory-safety guards survive release builds (V05 R1):**
  guards whose failure would corrupt memory no longer compile out under
  `NDEBUG`: scissor-stack push, the CONTENT-slot count in layout begin/end,
  persistent-state size collisions in `wlx_get_state_impl`, and every internal
  allocation result now abort with a `wollix fatal:` message instead of writing
  out of bounds or dereferencing NULL. Exception: a layout whose slot count
  exceeds `WLX_CONTENT_SLOTS_MAX` with CONTENT slots present clamps in release
  (warns on stderr and disables CONTENT tracking for that layout - CONTENT
  slots fall back to min size) rather than aborting. The assert-vs-hard-assert
  policy is documented in the header preamble (ASSERTION POLICY). Covered by
  the new `tests/test_hard_assert.c` NDEBUG death-test binary, wired into
  `make test`.
- **Layout over-allocation diagnostic (`WLX_DEBUG`):** a linear layout whose slot
  sizes resolve to a boundary past its own extent (so the trailing slot overflows
  onto its neighbor) now emits a one-time warning through the existing debug warn
  channel (`warn_count` / `warn_cb`). The warning is suppressed when the layout or
  an ancestor clips (the overflow is contained) and is deduplicated per call-site.
  Zero footprint in release builds. Covered by `tests/test_slot_redistribute.c`.
- **Absolute pixel corner radius (`corner_radius`):** an opt-in `float
  corner_radius` decoration field on every bordered widget and container
  (`WLX_BORDER_FIELDS` / `WLX_CONTAINER_DECOR_FIELDS`, default `0`) declares the
  corner radius in **pixels**, where `roundness` is a fraction of the shorter
  side. `corner_radius > 0` overrides `roundness`; it is resolved centrally at
  draw time inside `wlx_draw_box` to the fraction the backends already consume
  (`clamp(2 * corner_radius / min(w,h), 0, 1)`), so two differently sized
  elements share the same pixel corner and the recorded command still carries a
  fraction - no command-buffer or backend change. Existing callers are
  bit-for-bit unchanged (`0` = unset). v1 honors it on the decor path
  (containers, grids, panels, scroll panels, and the chrome of `widget` /
  `label` / `button` / `inputbox`); widget primitives that draw their own
  rounded shapes (`checkbox`, `slider`, `progress`, `scrollbar`, `radio`) accept
  but ignore it.
- **First-class vertical gradient fill:** a two-stop vertical gradient is now a
  decoration field on every bordered widget and container. New
  `WLX_GRADIENT_FIELDS` (`gradient_top`, `gradient_bottom`) embed in
  `WLX_BORDER_FIELDS` and `WLX_CONTAINER_DECOR_FIELDS`; both zero-initialize to
  "disabled" (`gradient_top = {0}` is the enable gate, a zero `gradient_bottom`
  resolves to `gradient_top` for a uniform fill), so existing callers are
  bit-for-bit unchanged. `wlx_draw_box` emits the gradient **in place of** the
  solid fill, after soft effects and before borders, via a new command type
  `WLX_CMD_GRADIENT_V` (public `wlx_cmd_record_gradient_v`); the
  `wlx_draw_layout_decor` gate fires for a gradient-only container. At replay
  (and in immediate mode) the optional `WLX_Backend.draw_gradient_v` callback
  renders natively (Raylib: `DrawRectangleGradientV` sharp, rounded-band
  approximation for rounded rects) else a software fallback slices the rect into
  `max(1, rect.h / 4)` solid bands interpolating the stops. Widget-path stops
  carry the effective opacity (container stops pass through like `back_color`);
  `WLX_PERF` counts one command per element. New `wlx_color_lerp` helper; v1 is
  vertical two-stop only. Covered by `tests/test_gradient.c`. See
  `docs/WIDGETS.md` § Gradient fill fields.
- **Opt-in layout clipping:** `WLX_Layout_Opt` gains `.clip` (default `false`).
  When set, `wlx_layout_begin` clips its children to the post-padding content
  rect by beginning a scissor at begin and releasing it at end. The clip rect is
  intersected with the active clip before installing, so a `clip` layout inside a
  scroll panel (or another clip layout) never widens the visible region. The
  container's own chrome (background/border/glow/shadow) is recorded before the
  scissor and is never cropped; a child's effects are inside the clip and are
  cropped to the parent content rect. `wlx_panel_begin(.clip = true)` now routes
  through this shared path, and `wlx_layout_end` is the single owner of the
  scissor release (`wlx_panel_end` no longer ends the scissor itself); panel clip
  output is unchanged. Backends without `begin_scissor`/`end_scissor` no-op the
  recorded commands at replay. Grids do not expose `clip`; wrap a grid in a
  `clip` layout for cell containment.
- **Segmented progress self-containment:** `wlx_progress_cell_rect` now keeps
  every segmented cell inside its track at all widths. The inter-cell gap is
  compressed (down to 0) when the nominal gaps would fill the track, cell widths
  keep a 1px floor, and a trailing cell that still cannot fit is clamped to the
  track's right edge (collapsing to zero width) instead of drawing past it. The
  minimum segmented bar width drops to `segments` px (1px per cell, gap 0). This
  is an internal geometry fix; no public API or option change.
- **First-class glow and shadow:** a soft outer glow and a soft drop shadow are
  now decoration fields on every bordered widget and container. New
  `WLX_GLOW_FIELDS` (`glow_color`, `glow_spread`, `glow_rings`) and
  `WLX_SHADOW_FIELDS` (`shadow_color`, `shadow_offset_x`, `shadow_offset_y`,
  `shadow_blur`, `shadow_layers`) embed in `WLX_BORDER_FIELDS` and
  `WLX_CONTAINER_DECOR_FIELDS`; all fields zero-initialize to "effect disabled"
  (non-zero color is the enable gate), so existing callers are bit-for-bit
  unchanged. Each numeric knob resolves `<= 0` / `== 0` to the new
  `WLX_Theme.shadow` / `WLX_Theme.glow` sub-structs, then to a hard fallback
  (`8` px blur / `4` layers / `4` px spread / `3` rings); built-in presets need
  no edit. `wlx_draw_box` emits the effects before the element fill via two new
  command types `WLX_CMD_SHADOW` / `WLX_CMD_GLOW` (recorded with the public
  `wlx_cmd_record_shadow` / `wlx_cmd_record_glow`). At replay (and in immediate
  mode) the optional `WLX_Backend.draw_shadow` / `draw_glow` callbacks render
  natively when set, else a software fallback draws layered offset rounded rects
  / concentric expanding rounded rings; all in-tree backends use the fallback
  this cut. Effect colors flow through the same effective-opacity premultiply as
  fill/border. Emission is wired for `wlx_widget` / `wlx_label` / `wlx_button` /
  `wlx_checkbox` / `wlx_inputbox` / the scroll panel and the layout/grid
  container decor path. `wlx_slider` and `wlx_toggle` render the effect behind
  their thumb; continuous `wlx_progress` renders it behind the track and
  segmented `wlx_progress` behind the bounding run of filled cells. The
  dashboard demo's `dashboard_draw_glow` / `dashboard_draw_shadow` now delegate
  to the new recorders, and `dashboard_segmented_progress` expresses its neon
  run-glow through the `wlx_progress` glow options instead of a manual emitter.
- **`wlx_progress` segmented mode:** `WLX_Progress_Opt` gains `.segments`
  (`0` = continuous, the default; `> 0` = discrete cells) and `.segment_gap`
  (pixel gap between cells; `<= 0` resolves to the theme default). A new
  `WLX_Theme.progress.segment_gap` field supplies that default, falling back to
  `2px` when zero (built-in presets need no edit). In segmented mode the bar
  draws `round(value * segments)` filled cells in `fill_color` and the rest in
  `track_color`, with equal floor-rounded widths (the last cell absorbs the
  remainder) and transparent gaps - no continuous track box or border. The
  continuous path is unchanged for `segments == 0`. The dashboard demo's
  `dashboard_segmented_progress` helper now delegates its cells to
  `wlx_progress` (keeping its neon glow) and the demo-local
  `dashboard_segments_filled` helper is retired.
- **`wlx_label` aggregate text style and vertical metric:** `WLX_Label_Opt`
  gains an optional `.style` (`WLX_Text_Style`) and `.vertical_metric`
  (`WLX_Vertical_Metric`). When `.style.font_size > 0` the aggregate
  overrides the individual `font`/`font_size`/`spacing`/`front_color`
  fields (a fully-zero `style.color` falls back to the resolved
  `front_color`); otherwise existing per-field behavior is preserved.
  `.vertical_metric` defaults to `WLX_VMETRIC_LINE_HEIGHT` (no change);
  `WLX_VMETRIC_FONT_SIZE` centers fitted text on the font-size em box
  for consistent cap-height placement across backends whose line height
  exceeds the font size. Setting both `.style.font_size > 0` and the
  field `font_size > 0` emits a once-per-site warning under
  `WLX_DEBUG`. The dashboard demo's `dashboard_slot_text` helper now
  uses `wlx_label` with `.style` and `.vertical_metric = WLX_VMETRIC_FONT_SIZE`.
- **Dashboard demo scaffold (Stitch "Mechanical Glass"):** new `demos/dashboard/dashboard.c`
  plus demo-local `demos/dashboard/dashboard_theme.h` stub (included only by that TU,
  extending the `gallery_perf.h` local-header convention). Opens a themed Raylib window,
  clears to the Stitch dark background (`#0f1419`), and renders a placeholder label. New
  `make dashboard` target, wired into `make test-demos`. `wollix.h` and backends unchanged.
- **Vendored fonts:** Geist (Regular/Medium/SemiBold/Bold) and JetBrains Mono
  (Regular/Medium/Bold) under `demos/assets/` with their SIL Open Font License files, for the
  dashboard typography roles.
- **Dashboard token model (dark + light):** `demos/dashboard/dashboard_theme.h` now carries the
  Stitch-derived, dashboard-local design tokens as pure data - color roles + surface-container
  ramp, on-colors, status, table, glass-edge and glow colors, typography roles (family/weight
  intent + size + line-height + integer tracking), a strict 4px spacing scale, a radius scale,
  and per-effect intent - as `dashboard_tokens_dark` / `dashboard_tokens_light`. A runtime
  resolver (`dashboard_font_resolve` / `dashboard_type_font`) maps typography intent to loaded
  Geist / JetBrains Mono handles. New `tests/test_dashboard_tokens.c` token-integrity suite.
  `wollix.h` and backends remain unchanged.
- **Dashboard `WLX_Theme` mapper:** `dashboard_wlx_theme(mode, fonts)` in
  `demos/dashboard/dashboard_theme.h` builds a `WLX_Theme` from the active mode's tokens each
  frame - baseline subset (background, foreground, surface, border, accent, padding, roundness,
  font/size) plus widget overrides for input focus, slider, checkbox, toggle, radio, progress,
  and scrollbar. The dashboard demo now renders a token-driven title and the ordinary widgets
  under the mapped theme, switching dark/light with `M` (or a `light` argv). New
  `tests/test_dashboard_theme.c` mapper suite.
- **Dashboard component recipes:** `demos/dashboard/dashboard_components.h` adds dashboard-local
  components built from existing primitives + the token model - glass module with asymmetric
  edge strokes, technical primary / glass secondary buttons, technical input, status
  chip / badge / pulsing pip, dense data table (header bg, zebra, grid lines), segmented
  progress bar, navigation sidebar, and a responsive 12-to-4 column grid helper. The demo gains
  a components showcase view (`TAB` switches views; a `widgets` argv starts on the widgets view).
  New `tests/test_dashboard_components.c` suite covers the pure geometry/state helpers.
  `wollix.h` and backends remain unchanged.
- **Dashboard Overview screen (Stitch replica):** the dashboard demo's primary view is now a
  faithful rebuild of the Stitch dark "Wollix Explorer | Overview" reference - a top navigation
  bar, a left sidebar (nav links + Deploy Build + footer), and a scrollable main area with three
  hero stat cards (segmented usage bars) and a 12-column grid (Basic Widgets + Structural
  Layouts, a tabbed feature-card panel + a scanline Terminal Logs panel, Integrations + a
  gradient Visual Laboratory). Colors adapt per mode to track both the Stitch dark and light
  references (cyan vs blue accent, light-on-dark vs dark-on-light overlays, and the
  terminal/log treatment), with identical layout and content. Radii, borders, typography roles,
  and the scroll/clip regions track the references. Material-Symbols icons and the remote images
  are drawn as geometric placeholders. `TAB` switches to the ordinary-widgets mapping view; a `widgets` argv
  starts there. New `WLX_DASHBOARD_SHOT=<file>` env captures a screenshot for offline
  verification. `wollix.h` and backends remain unchanged.
- **Dashboard visual effects (primitive-only):** `demos/dashboard/dashboard_effects.h` adds
  layered-primitive approximations - outer glow / highlight, soft shadow, vertical gradient,
  scanline overlay, and a frosted backdrop-blur stand-in (darkened/desaturated translucent
  fill) - plus pure color helpers (lerp, desaturate, blur tint, glow falloff). Wired into the
  demo as module shadows, a page gradient backdrop, an active segmented-bar glow, and a
  dedicated "Visual effects" section. New `tests/test_dashboard_effects.c` suite. True
  backdrop blur needs a core change and is deferred. `wollix.h` and backends remain unchanged.

### Changed
- **The published web demo and canonical showcase are now the
  dashboard.** `make wasm-site` now packages the bare-WASM **dashboard** into
  `dist/wasm-demo/` (the GitHub Pages artifact), so the demo URL is unchanged but
  serves the dashboard. The gallery keeps building and coexists: `make gallery`,
  `make gallery_sdl3`, and the new `make gallery-wasm-site` (into
  `dist/gallery-demo/`); `make dashboard-wasm-site` is now an alias of
  `make wasm-site`. `docs/DASHBOARD_DESIGN_SYSTEM.md` is now the canonical
  showcase design reference and supersedes `docs/DESIGN_SYSTEM.md`, which remains
  the reference for the core public theme contract.
- **Dashboard Overview elements are now functional, not decorative.** The Overview
  landing's previously static controls gained real, library-honest behavior (all
  demo-local; no core change): the Basic Widgets and Structural Layouts lists and the
  capability cards deep-link into the Components/Layouts sections; the top-bar search
  filters those lists in place; the "Active State"/"Preview" tabs switch and persist
  (Active State hosts live checkbox/toggle/slider/button controls); Terminal Logs now
  renders a live in-app action log (navigation, theme changes, deploy, tab switches)
  in a scroll panel, newest first with timestamps, replacing the hardcoded lines;
  Deploy Build posts a real build sequence to that log; the bell tints to the accent
  while the log holds unread entries and clears on click; Settings and "Launch Lab"
  open the Theme Lab section; and the "Visual Laboratory" panel's fictional
  physics/luminosity copy was rewritten to describe Theme Lab honestly. The identity
  avatar stays intentionally static (no fabricated account).
- **Image-capable `button` / `label` crop an oversized image to the widget instead
  of overflowing it.** Widget drawing is not scissored, so an explicit `image_size`
  (or a fixed image beside text) larger than a squeezed content rect previously drew
  past the control's edge. The image + text path now keeps the image at its requested
  size and crops it to the content rect via a new geometric blit-clip
  (`wlx_clip_textured_blit`: intersect the destination, then narrow the source
  proportionally), clipping the glyph at the edge rather than scaling it down; the
  image-only path sizes through `wlx_get_align_rect`, which already clamps to the
  content rect; an image fully outside the rect draws nothing. Covered by
  `tests/test_button_image.c`.
- **Per-side border forwarding behind one macro (V05 R7, internal):** the
  eight per-side border fields every chrome-drawing widget forwards into
  `wlx_border_sides_for_widget` now go through `WLX_BORDER_SIDES_ARGS(opt)`
  at all seven call sites; adding a per-side field is a one-macro change.
- **Min/max redistribution scratch rides the frame arena (V05 R4, internal):**
  the freeze-and-redistribute pass in the offset solver no longer heap-allocates
  its working buffers when a constrained layout exceeds `WLX_OFFSET_STACK_LIMIT`
  slots. The new context-aware entry `wlx_compute_offsets_ctx` takes one
  combined block from the frame byte-scratch arena (reclaimed by the per-frame
  reset); the ctx-less `wlx_compute_offsets` remains for standalone callers
  with a hard-checked heap fallback. A steady-state frame of a static UI now
  performs **zero** heap allocations, locked in by a new `WLX_PERF` test
  (`perf_steady_state_zero_allocations`). Offset math is unchanged.
- **Label/button content emission unified (V05 R5, internal):** the
  three-branch image/text block (measure, auto-size, layout, fit, draw) and
  the tint/gap resolver tail that were pasted into both widgets now live in
  `wlx_draw_widget_content` / `wlx_resolve_widget_content`. Rendering is
  unchanged; button text keeps line-height centering (the `.vertical_metric`
  cap-height knob remains label-only by decision).
- **Glyph + label row layout unified (V05 R6, internal):** checkbox, toggle,
  and radio share `wlx_layout_glyph_row` for the measure / combined-block /
  align / split sequence. Per-widget row quirks are preserved exactly
  (checkbox: always-reserved label padding, top-aligned glyph, label height
  extending to the content bottom, optional `full_slot_hit`; toggle/radio:
  collapsed empty-label space, vertically centered glyph).
  `WLX_CHECKBOX_LABEL_PADDING_FACTOR` was renamed to the shared
  `WLX_GLYPH_ROW_LABEL_PADDING_FACTOR` (internal constant).
- **Scratch allocation converged on the sub-arena primitives (V05 R3,
  internal):** `wlx_scratch_alloc`, `wlx_dyn_scratch_alloc`, and
  `wlx_scratch_alloc_bytes` are now thin wrappers over `wlx_sub_arena_alloc` /
  `_alloc_bytes`, restoring the alignment power-of-two and `size_t`-overflow
  asserts the byte path had dropped. A new `wlx_sub_arena_extend_to` primitive
  replaces the four hand-rolled reserve/count/high-water sequences in
  `wlx_create_layout_auto`, `wlx_create_grid_auto`, and both dynamic-growth
  paths in `wlx_get_slot_rect`; every bump of the arena invariant now lives
  inside `wlx_sub_arena_*`. No allocation-pattern or layout-behavior change.
- **Slot min/max redistribution is now the default.** When a slot clamps to its
  min or max, its surplus/deficit is redistributed to unfrozen flex/auto siblings
  so the resolved boundary stays at `total`. This changes resolved sizes only for
  layouts that use min/max-constrained slots; constraint-free layouts are
  byte-for-byte unchanged (gated on `has_constraints`). Define
  `WLX_SLOT_SINGLE_PASS_CLAMP` to opt out and restore the legacy single-pass
  clamp. The former opt-in `WLX_SLOT_MINMAX_REDISTRIBUTE` is now a deprecated
  no-op, accepted but ignored for source compatibility. Redistribution cannot
  remove a physical overflow when fixed + min sizes exceed the container; use an
  opt-in layout `.clip` to contain that. See `docs/LAYOUT_MODEL.md` § Redistribute
  Mode.
- **Dashboard chrome on native surfaces:** the dashboard demo no longer hand-places
  `wlx_cmd_record_*` chrome against parent rects. Topbar/sidebar/terminal fills, hairlines,
  and panel outlines moved onto container `.back_color` and (per-side) border decor; icon
  boxes, the terminal window dots, and the status-chip/status-pip discs moved onto
  slot-claiming `wlx_widget`s (square + `roundness = 1.0` renders true discs via the
  box->circle fallback); the badge pill is now a single `wlx_label` `.show_background`; the
  data table expresses its header/zebra fills and grid rules through per-row `.back_color`
  and per-cell borders; the status-pip halo uses first-class `.glow_*`. The unused
  `dashboard_draw_glow` / `dashboard_draw_shadow` / `dashboard_draw_frost` helpers were
  deleted (redundant with first-class glow/shadow decor and container tints); the pure color
  helpers and the scanline draw are retained. The live Overview render is unchanged within
  sub-pixel border-resolver tolerance. The visual-lab image gradient now uses the first-class
  `.gradient_top` / `.gradient_bottom` decor (see Added), so `dashboard.c` is free of raw
  `wlx_cmd_record_*` calls; the scanline overlay is the lone documented demo-local residual.

### Fixed
- **Slice-only backends pass the readiness check (V05 R8):**
  `wlx_backend_is_ready` required the legacy NUL-terminated `draw_text` /
  `measure_text` callbacks even though the slice entry points are the
  documented preferred contract, so a slice-only backend failed the readiness
  assert. Readiness now accepts either form per direction. Also fixed an
  `||`/`&&` precedence slip in `wlx_draw_text_slice`'s immediate-mode assert
  that bound the message to the wrong operand. Covered by the new
  `tests/test_slice_backend.c` suite (readiness matrix plus deferred and
  immediate rendering through the slice callback).
- **Toggle and radio honor `.wrap` (V05 R9a):** both option structs carried
  the wrap field but the draw call hardcoded no-wrap; the field is now passed
  through like checkbox. Default remains `false`, so behavior changes only
  for callers who set it.
- **One-byte out-of-bounds read on the legacy text fallback (V05 R2):**
  `wlx_span_measure_text` and `wlx_draw_text_span_immediate` probed
  `text[len] == '\0'` to skip the temporary copy; for a slice ending exactly at
  the end of an allocation that read one byte past the span. The legacy path
  (backends without `draw_text_slice` / `measure_text_slice`) now always copies
  via a new shared `wlx_cstr_tmp_begin/end` helper, which also replaces the
  three hand-rolled stack-or-heap copy blocks (measure, draw, deferred-replay
  dispatch). No in-tree backend is affected - all implement the slice
  callbacks.

## [0.5.0] - 2026-05-23

### Added
- **Image widget:** `wlx_image` with `WLX_Image_Scale` (`STRETCH`/`FIT`/`FILL`/`NONE`),
  `WLX_Image_Opt` (alignment, tint, source sub-rect, opacity), and `demos/image`.
- **Image-capable button:** `WLX_Button_Opt` gains `texture`, `texture_src`, `texture_scale`,
  `texture_tint`, `image_placement`, `image_size`, `image_text_gap`; new `WLX_Image_Placement`
  enum (`LEFT`/`RIGHT`/`TOP`/`BOTTOM`). New `demos/button_image` demo.
- **Image-capable label:** same image surface as button via `WLX_Label_Opt`. New `demos/label_image` demo.
- **Image-capable checkbox texture mode:** `WLX_Checkbox_Opt` gains `tex_checked_src`,
  `tex_unchecked_src`, `tex_checked_tint`, `tex_unchecked_tint`. Both tints fold through the
  opacity stack; texture mode now requires both state textures and defaults tint to `WLX_WHITE`.
- **Content padding for all widgets:** `WLX_CONTENT_PADDING_FIELDS` (`content_padding`,
  `content_padding_top/right/bottom/left`) added to every widget and chrome container;
  `WLX_PADDING_USE_THEME` sentinel opts into `theme->padding`. Defaults are zero so existing
  call sites are pixel-stable.
- **Disabled-state Phase 1:** `.disabled` option on `wlx_button`, `wlx_checkbox`, `wlx_inputbox`,
  `wlx_slider`, `wlx_toggle`, and `wlx_radio`; `theme->disabled_brightness` and
  `theme->disabled_opacity` knobs; `WLX_DEFAULT_DISABLED_OPACITY` constant (`0.55f`) shared
  across built-in presets. Coverage rule documented in `docs/WIDGETS.md`.
- **WASM texture support:** `wlx_wasm_texture_create` / `wlx_wasm_texture_destroy` C helpers;
  JS host owns a per-texture `OffscreenCanvas` registry copied at upload time. Full RGB tint
  is supported via a source-space variant cache: primary path uses `ctx.filter feColorMatrix`;
  fallback uses Canvas 2D `multiply` compositing. Alpha applies per-draw via `ctx.globalAlpha`.
- **Gallery Lucide icon atlas (32 icons, four tiers):** `demos/assets/wlx_icons.h` is now a
  576x120 white-alpha atlas at 16/24/32/48 px. `gallery_icon_src_for()` picks the sharpest tier
  at the call-site size. Source SVGs and manifest under `demos/assets/icons/`.

### Changed
- **Breaking:** `WLX_Split_Opt` and `WLX_Panel_Opt` replace `.padding*` fields with
  `.content_padding*`. `WLX_PADDING_FIELDS`, `WLX_PADDING_DEFAULTS`, and `WLX_RESOLVE_PADDING`
  macros removed. Rename `.padding` → `.content_padding` (and per-side variants) to migrate.
- **Breaking:** `pushed_id` fields on `WLX_Widget_Frame` and `WLX_Scroll_Panel_State` renamed to
  `bool pushed_scope`; `pushed_scope_id` on `WLX_Layout` renamed to `pushed_scope`.
- Separator now respects the opacity stack and `theme->opacity` (was silently ignored).
- Gallery spacing roles (`space_shell`, `space_panel`, `space_heading_*`, `gap_dense`, etc.)
  derived from `WLX_Theme.padding` instead of hard-coded literals.
- `wlx_widget_impl` draw rect no longer rounded with `ceilf`; matches all other widget paths.

### Fixed
- Fixed incorrect cast in `wlx_scroll_panel_frame_begin`.

### Internal
- `WLX_Checkbox_Opt` and `WLX_Inputbox_Opt` embed `WLX_BORDER_FIELDS`/`WLX_BORDER_DEFAULTS`
  instead of hand-rolled border fields.
- `wlx_resolve_content_rect_full` + `WLX_RESOLVE_CONTENT_RECT` collapse the common
  padding/clamp/inset three-liner used by label, button, checkbox, slider, progress, toggle, radio.
- `WLX_RESOLVE_VISUAL_STATE` macro unifies resolver tails; `wlx_color_hover_tint` centralizes
  the hover-tint gate across all interactive widgets.
- `wlx_scope_push`/`wlx_scope_pop` unify the `.id` → id-stack push/pop pattern used by every
  frame helper. Under `WLX_DEBUG`, `wlx_end` asserts the id-stack returns to zero each frame.
- `wlx_contribute_to_parent_layout` (`WLX_Parent_Contribution`) consolidates parent
  content-tracking for `wlx_widget_begin`, `wlx_layout_end`, and scroll-panel.
- `bool wrap` split from `WLX_TEXT_TYPOGRAPHY_FIELDS` into `WLX_TEXT_WRAP_FIELDS`; slider
  resolver aligned with shared `wlx_resolve_typography`/`wlx_resolve_border` helpers.

## [0.4.0] - 2026-05-09

### Added
- **Slice-aware text paths:** added public `wlx_measure_text_slice()` and
  `wlx_draw_text_slice()` helpers, optional `WLX_Backend.draw_text_slice` /
  `WLX_Backend.measure_text_slice` callbacks, and slice-first core/replay
  routing while preserving C-string compatibility.
- **Performance diagnostics:** added opt-in `WLX_PERF` core and backend
  snapshots, gallery perf builds with summaries/CSV output, public diagnostics
  docs, and regression tests.
- **Backend text caches:** added retained SDL3 `TTF_Text` caching with font
  variants, flush/lifecycle helpers, and counters; added Raylib text
  measurement caching with cap-zero disable, generation-bump clearing, and
  cache stats.
- **Gallery and design system updates:** added a grouped gallery shell,
  Overview, Semantic Tokens, Theme Lab, Brand theme preview, responsive section
  templates, refreshed gallery assets, and public design-system documentation.
- **Panel and typography options:** added panel body-frame controls on
  `WLX_Panel_Opt` and restored opt-in `spacing` across text style and widget
  typography options.

### Changed
- Reworked fitted text into a UTF-8-safe line/run model with explicit newline
  handling, shared cursor layout, fewer emitted text commands, and private
  builder refactors that keep public APIs stable.
- Updated SDL3 and Raylib text rendering paths for better measurement reuse,
  coordinate snapping, font scaling, and custom-font spacing behavior.
- Improved gallery layout behavior around section splits, theme controls,
  status chrome, semantic colors, and version display.
- Refined content sizing and vertical parent height accounting for more stable
  nested layout behavior.

### Fixed
- Fixed checkbox label width math, slider fill/roundness consistency, missing
  widget ID scopes, Theme Lab padding/preview sizing, and stale gallery version
  display.
- Fixed fitted-text and inputbox clipping so scissor scopes are installed only
  when needed and cursor clipping remains independent.
- Hardened SDL3 text cache teardown, renderer-change invalidation,
  font-variant fallback paths, and text rasterization stability.

## [0.3.0] - 2026-04-26

### Added
- Scoped container IDs: `WLX_Layout_Opt`, `WLX_Grid_Opt`, `WLX_Grid_Auto_Opt`,
  `WLX_Panel_Opt`, and `WLX_Split_Opt` now accept `const char *id`, pushing a
  scope ID for the full container body. `wlx_scroll_panel_begin` /
  `wlx_scroll_panel_end` now do the same for scroll-panel bodies. The identity
  model is now documented in `wollix.h` and `docs/API_REFERENCE.md`, including
  Widget ID / State ID / Scope ID roles and guidance on when
  `wlx_push_id` / `wlx_pop_id` is still needed.

  **Migration note:** callers that both pass scroll-panel `.id` and wrap the
  panel body in manual `wlx_push_id` / `wlx_pop_id` calls will see descendant
  state keys change because the panel scope now stays active for the full body.
- New widgets and styling APIs: added `wlx_progress`, `wlx_toggle`,
  `wlx_radio`, and `wlx_separator`; added rounded backgrounds and borders for
  widgets and containers; and added per-slot / per-grid-cell decoration plus
  one-shot style overrides.
- Theming additions: added built-in `wlx_theme_glass`, theme sub-structs for
  toggle, radio, and progress styling, advisory size/style constants, and
  `WLX_SHORT_NAMES` aliases for `progress`, `toggle`, and `radio`.
- Layout additions: added per-side padding across layouts, panels, grids,
  splits, and scroll panels, plus per-slot `gap` support.
- Backend and web additions: `WLX_Backend` now supports
  `draw_rect_rounded_lines`, plus optional `draw_circle` and `draw_ring`
  callbacks with widget-level fallbacks. Raylib and WASM expose native
  circle/ring support, SDL3 now includes rounded-shape tessellation helpers,
  and the bare-WASM backend/browser host gained optional FPS limiting.
- Demo and docs additions: added `demos/auth.c`, expanded the gallery with
  themed control sections and layout examples, and added `docs/CORE_PATTERNS_GUIDE.md`
  plus `docs/SENTINEL.md`.

### Changed
- `gallery.c` is now the main cross-backend gallery source for Raylib, SDL3,
  and WASM, with backend-specific setup moved into platform layers and the
  current demo layout retuned for a wider sidebar.
- `gallery.c` now derives shared demo chrome from a private gallery semantic
  helper layer, centralizing elevated surfaces, muted text, selection,
  border-emphasis, and status or destructive treatment without expanding the
  public `WLX_Theme` API.
- The same gallery semantic helpers now drive scroll-panel lists, theme-preview
  cards, helper metadata, and progress-state badges so the proving surfaces use
  the private token roles beyond shell chrome.
- Default rendering is now deferred through a per-frame command buffer
  replayed by `wlx_end`; use `wlx_begin_immediate` to opt out. Public examples
  and docs now consistently call `wlx_end(ctx)` before `EndDrawing()` /
  `SDL_RenderPresent(ren)`.
- `WLX_Context` per-frame storage now lives in `WLX_Arena_Pool`, with new
  `wlx_context_init` and `wlx_context_init_ex` entry points plus
  allocator-group configuration.
- Theme presets and demo styling were refreshed across dark, light, and glass
  modes, and toggle/radio label placement now respects the `align` field via
  `wlx_get_align_rect`.
- Text measurement, wrapping, and input/gallery sizing were refined for more
  stable two-pass layout behavior and cleaner demo ergonomics.

### Changed (Breaking)
- **Breaking:** `WLX_Theme.toggle` gained `track_to_height_ratio` (default 0 =
  use 2.0) and `thumb_inset_ratio` (default 0 = use 0.15). `WLX_Theme.radio`
  gained `selected_inset_ratio` (default 0 = use 0.25). `WLX_Theme` gained a
  global `min_rounded_segments` field (built-in presets set to 16) replacing
  the hardcoded `< 16 ? 16` clamp in toggle and radio impls. Custom themes
  that zero-initialize from struct literals gain the new fields at zero, which
  preserves previous visual output.
- **Breaking:** `WLX_Theme` gained a `progress` sub-struct with `track`,
  `fill`, and `track_height` fields. `wlx_resolve_opt_progress` now reads
  from `theme->progress` first and falls back to `theme->slider.track` /
  `theme->accent` only when the progress-specific fields are zero. Custom
  themes that zero-initialize the new sub-struct retain previous visual output.
  Built-in presets (`wlx_theme_dark`, `wlx_theme_light`, `wlx_theme_glass`)
  have been updated with dedicated progress colors.

### Fixed
- Fixed nested CONTENT bootstrap deadlocks by seeding unmeasured slots,
  improving intrinsic height contribution, and including child padding in
  linear parent measurements.
- Fixed overly noisy nested CONTENT debug warnings while preserving
  widget/content-slot diagnostics for real layout issues.
- Fixed gap handling so slot and grid rects no longer paint into visual gap
  space, and dynamic linear/grid paths now apply spacing consistently.
- Fixed dynamic-layout and nested-static-layout contention by moving dynamic
  offsets into a dedicated `dyn_offsets` arena.
- Fixed `wlx_widget` so opacity and hover brightness apply to border color as
  well as fill color.
- Fixed sentinel resolution for negative and float-valued option fields,
  including border width, roundness, scrollbar width, and hover-brightness
  fields.
- Fixed `WLX_Cmd_Range.parent_range_idx` back to `int` with
  `WLX_NO_RANGE == -1`, removing redundant casts and restoring the intended
  internal sentinel handling.
- Fixed WASM host input edge cases, SDL3 multisampling, a dangling-pointer bug
  in `wlx_grid_begin_impl`, content-based debug-warning deduplication, and
  assorted demo sizing issues.
- Fixed documentation drift around backend requirements, sentinel
  conventions, the identity model, and frame-loop ordering.

### Removed
- Deprecated `wlx_is_unset()` removed. Use `wlx_is_negative_unset()` for `-1`
  sentinel fields and `wlx_is_float_unset()` when other negative values are
  valid.
- **Breaking:** Removed `WLX_Grid_Cell_Opt` and `wlx_default_grid_cell_opt`.
  `row_span` and `col_span` now live on `WLX_Slot_Style_Opt` (defaults remain
  `1`), and `wlx_grid_cell()` now takes `WLX_Slot_Style_Opt` directly. Calls
  like `wlx_grid_cell(ctx, r, c, .row_span = 2, .col_span = 2)` still work,
  but named `WLX_Grid_Cell_Opt` variables must migrate to `WLX_Slot_Style_Opt`.
- Removed outdated `demos/gallery_new.c` after folding its content into the
  main gallery flow.

### Internal
- Introduced shared helper and macro layers for command recording, widget
  frames, layout/container decoration, padding, opacity, typography, border
  resolution, and box drawing.
- Unified the five layout-begin entry points behind shared frame/common
  helpers, extracted the CONTENT sizing lifecycle into named helpers,
  decomposed `wlx_scroll_panel_begin_impl`, and moved widget wrappers onto a
  balanced frame lifecycle.
- Refactored per-frame storage around `WLX_Arena_Pool`, `WLX_Sub_Arena`, a
  WASM page pool, `dyn_offsets`, and `WLX_ARENA_POOL_FIELDS(X)`, while
  switching layout internals to on-demand offset/content-height accessors.
- Added SDL3-local tessellation helpers and expanded regression coverage with
  new suites including `test_circle_dispatch`, `test_cmd_replay`,
  `test_container_scope`, `test_dyn_offsets`, `test_rounding`,
  `test_slot_style`, `test_sub_arena`, `test_text_layout`, `test_wasm_pool`,
  `test_widget_wrapper`, and `test_widgets`.

## [0.2.0] - 2026-04-07

### Removed
- **Breaking:** Removed `wlx_checkbox_tex` compatibility macro and
  `checkbox_tex` short alias. Use `wlx_checkbox` with `.tex_checked` /
  `.tex_unchecked` fields instead (drop-in replacement).

### Changed
- **Breaking:** Renamed `.boxed` to `.show_background` on `WLX_Label_Opt`,
  `WLX_Checkbox_Opt`, and `WLX_Checkbox_Tex_Opt`. Removed `.boxed` from
  `WLX_Button_Opt` entirely (it was dead code — buttons always draw their
  background). Checkbox/checkbox_tex opts gain a new `full_slot_hit` field
  (default `true`) that controls whether the full slot rect is used for
  hover/click interaction, decoupling hit-testing from the visual background.
  Migration: `.boxed = true` → `.show_background = true` on labels and
  checkboxes; remove `.boxed` from button calls.
- **Breaking:** Renamed `wlx_textbox` to `wlx_label` (and `WLX_Textbox_Opt`
  to `WLX_Label_Opt`). Search-replace `wlx_textbox` → `wlx_label` in your
  code to migrate.
- **Breaking:** Interaction IDs no longer include a per-frame sequential counter.
  IDs are now `hash(file, line) ^ id_stack_hash`, matching persistent state IDs.
  Loops that emit interactive widgets MUST use `wlx_push_id()`/`wlx_pop_id()`.
- **Breaking:** `wlx_resolve_opt_*` functions now take `const WLX_Context *`
  instead of `const WLX_Theme *` to access the context opacity stack.
- Layout dimensions switched from `int16_t` to `float` with pixel-aligned
  rounding for sub-pixel accuracy.
- Refactored `wlx_widget()` to use `WLX_Widget_Opt` struct with designated
  initializer syntax (e.g. `wlx_widget(ctx, .color = red)`), replacing the
  old positional color argument.
- Refactored state pool from a linear array to an open-addressing hashmap for
  faster persistent state lookups.
- Slider value area uses fixed width for consistent geometry across values.

### Added
- **Three-layer opacity model:** final opacity is
  `widget.opacity * theme.opacity * ctx_stack_opacity`. Each layer defaults
  to 1.0 (fully opaque) when omitted. See `docs/OPACITY.md`.
  - Per-widget `.opacity` field on all widget option structs (negative
    sentinel = unset).
  - `WLX_Theme.opacity` field for global UI transparency.
  - `wlx_push_opacity()` / `wlx_pop_opacity()` / `wlx_get_opacity()` for
    scoped region-level opacity. Nested pushes multiply automatically.
  - `wlx_resolve_opacity()` and `wlx_color_apply_opacity()` helpers.
- **Layout sizing:** `WLX_SIZES` macro and `wlx_layout_begin_s` for
  auto-counted slot size arrays. `wlx_layout_auto_slot` for dynamic
  mixed-size layouts. `WLX_SIZE_CONTENT` and `WLX_SIZE_FILL` slot size
  types for content-driven and viewport-relative sizing.
- **Compound panel widget:** `wlx_panel_begin` / `wlx_panel_end` — a
  capacity-based CONTENT layout with optional heading label. Eliminates
  manual slot counting for all-CONTENT layouts. Pre-allocates 32 CONTENT
  slots by default; unused slots contribute 0px. See `docs/WIDGETS.md`
  and `docs/API_REFERENCE.md`.
- **Compound split widget:** `wlx_split_begin` / `wlx_split_next` /
  `wlx_split_end` — a two-pane split layout with independent scroll panels.
  Replaces the common 6-pair begin/end sidebar+content pattern with 3 calls.
  Configurable pane sizes, gap, fill behavior, and per-pane background colors
  via `WLX_Split_Opt` designated initializers. See `docs/WIDGETS.md` and
  `docs/API_REFERENCE.md` for full documentation.
- **Border support:** `border_color` and `border_width` fields on widget
  option structs. Border thickness clamped to 1px minimum with alpha scaling
  for sub-pixel values.
- **Debug instrumentation:** `WLX_DEBUG` compile-time mode with
  `WLX_Debug_Companion` for content-slot oscillation detection, site-based
  warning system, and vertical bounding checks. Warns when the same
  call-site is hit multiple times per frame without `wlx_push_id()`.
- **Inputbox improvements:** `wlx_inputbox_handle_keys` for extracted key
  handling. Width guard guaranteeing minimum `font_size * 3` pixels.
  `content_padding` auto-shrink when slot constrains widget height.
- `wlx_parent_rect()` and `wlx_viewport_rect()` layout query helpers.
- Content height tracking for horizontal and vertical layouts.
- `WLX_Scratch_Bytes` byte-level scratch arena.
- Optional `.id` field on all widget option structs for explicit string-based
  identity (e.g. `.id = "my_button"`). When set, the string is hashed and
  pushed onto the ID stack automatically, giving widgets stable IDs independent
  of source location.
- `wlx_hash_string()` helper — djb2 hash for string-to-ID conversion.
- SDL3_ttf font support in the SDL3 backend (`wollix_sdl3.h`).
- Inter and Public Sans font assets in `demos/assets/`.
- New demos: `border_demo`, `opacity_demo` (three-layer model).
- Expanded `gallery.c` with all new features.
- Updated `font_demo.c` with new font showcases.
- New test suites: `test_auto_layout`, `test_split`, `test_panel`,
  `test_opacity_stack`.
- Expanded existing test suites: `test_layout_math`, `test_edge_cases`,
  `test_scroll_panel`, `test_interaction`.
- New documentation: `docs/OPACITY.md`.
- Expanded `docs/API_REFERENCE.md`, `docs/LAYOUT_MODEL.md`,
  `docs/WIDGETS.md`.
- CI: Raylib and SDL3 demo builds, sanitizer tests, `-Werror` test.

### Fixed
- `active_id_seen` tracking bug where stale active IDs could persist across
  frames when the originating widget was removed.
- Auto-height scroll panel content height double-counting regression.

## [0.1.0] - 2026-03-21

### Added
- Initial release of wollix
- Single-header immediate-mode GUI library
- Raylib backend (`wollix_raylib.h`)
- SDL3 backend (`wollix_sdl3.h`)
- Flexbox-inspired layout system (row, column, wrap)
- Grid layout support
- Scrollable panels
- Widget library: buttons, checkboxes, sliders, text input, labels
- Theming and opacity support
- UTF-8 text handling
- Demo programs and documentation
