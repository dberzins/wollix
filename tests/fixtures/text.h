// text.h - text corpora that several runner files share: grapheme
// clusters by byte length, and the line-separator corpora.

#ifndef TESTS_FIXTURES_TEXT_H_
#define TESTS_FIXTURES_TEXT_H_

// Corpus (byte lengths in brackets).
#define GR_MARK     "\xCC\x81"                           /* [2] U+0301 */
#define GR_EACUTE   "e" GR_MARK                          /* [3] e + U+0301 */
#define GR_CYR      "\xD0\xB0\xD2\x83"                   /* [4] a + U+0483 */
#define GR_MAN      "\xF0\x9F\x91\xA8"                   /* [4] U+1F468 */
#define GR_WOMAN    "\xF0\x9F\x91\xA9"                   /* [4] U+1F469 */
#define GR_GIRL     "\xF0\x9F\x91\xA7"                   /* [4] U+1F467 */
#define GR_ZWJ      "\xE2\x80\x8D"                       /* [3] U+200D */
#define GR_FAMILY   GR_MAN GR_ZWJ GR_WOMAN GR_ZWJ GR_GIRL /* [18] */
#define GR_HEART    "\xE2\x9D\xA4\xEF\xB8\x8F"           /* [6] U+2764 U+FE0F */
#define GR_THUMBS   "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD"   /* [8] U+1F44D U+1F3FD */
#define GR_RI_L     "\xF0\x9F\x87\xB1"                   /* [4] U+1F1F1 */
#define GR_RI_V     "\xF0\x9F\x87\xBB"                   /* [4] U+1F1FB */
#define GR_FLAG     GR_RI_L GR_RI_V                      /* [8] */
#define GR_SCOTLAND "\xF0\x9F\x8F\xB4" \
    "\xF3\xA0\x81\xA7\xF3\xA0\x81\xA2\xF3\xA0\x81\xB3\xF3\xA0\x81\xA3\xF3\xA0\x81\xB4" \
    "\xF3\xA0\x81\xBF"                                   /* [28] flag, 5 tags, terminator */

// The corpora shared by the equivalence and tail tests: LF, CRLF, mixed
// separators (incl. lone CR), UTF-8 multibyte at line boundaries, empty
// text, trailing newline, consecutive empty lines, and no-newline text.
static const char *ep_corpora[] = {
    "alpha\nbeta\ngamma",
    "alpha\r\nbeta\r\ngamma",
    "a\nbb\r\nccc\rdddd",
    "h\xC3\xB6la\nw\xC3\xB6rld\n\xC3\xB6",
    "",
    "trailing\n",
    "\n\n\n",
    "one line without newline",
};
#define EP_CORPUS_COUNT_ (sizeof(ep_corpora) / sizeof(ep_corpora[0]))

#endif // TESTS_FIXTURES_TEXT_H_
