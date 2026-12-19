/* folio_state を作るときに渡すポートの束（ADR 0029 / 0079）。引数の数が C-012 の
 * 4 つで飽和したので、署名ではなくこの型が増える側になる（ADR 0028 の決定 2 の予告）。
 * どれも借りるだけで、束そのものは呼び出しの間しか生きなくてよい（folio_state は各
 * ポートを複製して持つ）。ポートの adapter は state より長く生きていなければならない。
 * 全メンバーが独立に妥当なので完全型で公開する（C-003 の例外）。 */
#ifndef NENEFOLIO_FOLIO_PORTS_H
#define NENEFOLIO_FOLIO_PORTS_H

struct appearance_port;
struct persistence_port;
struct regex_port;
struct web_link_port;
struct clipboard_port;
struct transfer_port;
struct image_port;
struct clock_port;

struct folio_ports
{
    const struct persistence_port *_Nonnull persistence;
    const struct appearance_port *_Nonnull appearance;
    const struct regex_port *_Nonnull regex;
    const struct web_link_port *_Nonnull web_link;
    const struct clipboard_port *_Nonnull clipboard;
    const struct transfer_port *_Nonnull transfer;
    const struct image_port *_Nonnull images;
    /* #1517: today's date for a task's `@done(…)` (ADR0137 decision 3). */
    const struct clock_port *_Nonnull calendar;
};

#endif
