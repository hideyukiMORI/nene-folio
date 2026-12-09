/* 設定画面の 1 行の種別（ADR 0032 の決定 7）。行を足すたびに採用の閉じた switch が
 * 「その行で Enter を押したら何が起きるか」を決めさせる（C-002）。
 * HEADING はカーソルが止まらない段の見出しで、採用も印も無い。 */
#ifndef NENEFOLIO_SETTINGS_ROW_KIND_H
#define NENEFOLIO_SETTINGS_ROW_KIND_H

enum settings_row_kind : unsigned char
{
    SETTINGS_ROW_HEADING,
    SETTINGS_ROW_THEME,
    SETTINGS_ROW_LANGUAGE,
    SETTINGS_ROW_NUMBER,
    SETTINGS_ROW_MINIMAP,
    SETTINGS_ROW_FAVORITES_FIRST,
    SETTINGS_ROW_MOTION,
    SETTINGS_ROW_CARET_MOTION, /* #1414 */
    SETTINGS_ROW_CARET_TIME,   /* #1434 */
    SETTINGS_ROW_CARET_SPARKS, /* #1414 */
    SETTINGS_ROW_WINDOW,       /* #891 */
    SETTINGS_ROW_STORAGE,
    SETTINGS_ROW_ABOUT
};

#endif
