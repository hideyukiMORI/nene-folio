/* ui が自前で描く絵の種別（ADR 0033 の決定 3）。24 の viewBox の面のパスとして持ち、
 * 値を足したら塗り方の閉じた switch に枝を足させる（C-002）。 */
#ifndef NENEFOLIO_ICON_PAINT_KIND_H
#define NENEFOLIO_ICON_PAINT_KIND_H

enum icon_paint_kind : unsigned char
{
    ICON_PAINT_STAR,
    ICON_PAINT_STAR_OUTLINE,
    ICON_PAINT_CLOSE, /* 頭の右端の閉じる × */
    ICON_PAINT_MINIMIZE,
    ICON_PAINT_MAXIMIZE,
    ICON_PAINT_RESTORE,
    ICON_PAINT_LAYOUT_DRAWER,
    ICON_PAINT_LAYOUT_BOTH,
    ICON_PAINT_LAYOUT_NOTE,
    ICON_PAINT_SETTINGS,      /* 常設の設定の歯車 */
    ICON_PAINT_FOLD_COLLAPSE, /* 展開中のカテゴリ行の左の ▾ */
    ICON_PAINT_FOLD_EXPAND,   /* 折り畳み中のカテゴリ行の左の ▸ */
    ICON_PAINT_ADD,           /* 新しいカテゴリを作る + */
    ICON_PAINT_NEW_NOTE,      /* 紙の輪郭と追加記号（検索の欄の右の「新しいノート」） */
    ICON_PAINT_SELECTION,     /* 設定画面のいまの値の行に付く印 */
    ICON_PAINT_WARNING,       /* 失敗の箱の本文の左の三角の「!」（ADR 0035 の補正 13） */
    ICON_PAINT_SAVE,          /* 右上を45°で面取りした円盤（保存・ADR0060 の決定 6） */
    ICON_PAINT_SEARCH,        /* 虫眼鏡（このノート内を検索） */
    ICON_PAINT_MENU,
    ICON_PAINT_HELP,  /* 輪の中の「?」の面（ヘルプ・C様式の20pxで使う） */
    ICON_PAINT_COPY,  /* 重ねた2枚の紙の輪郭（コードブロックのコピー・ADR0098） */
    ICON_PAINT_CHECK, /* コピー済みを示すチェック */
    /* ノートの上部を畳む・戻す釦の山形（#1264）。MENU の山形と同じ太さで、箱の上下の中央。 */
    ICON_PAINT_CHEVRON_UP,
    ICON_PAINT_CHEVRON_DOWN,
    /* 戻る・進むの矢印（#1447）。太さ 2 の軸と、45° の矢じり。 */
    ICON_PAINT_ARROW_LEFT,
    ICON_PAINT_ARROW_RIGHT,
    /* 2つのタグの面の題の印（#1316）。荷札（このノートのタグ。穴は抜く）と # （タグで絞り込み）。
     */
    ICON_PAINT_TAG_LABEL,
    ICON_PAINT_TAG_HASH,
    /* しおり（#1426 / ADR 0132 の決定 16）。升目の横の中央の半分を使う、下に切れ込みのある帯。 */
    ICON_PAINT_BOOKMARK,
    /* アーカイブの箱（#1545）。ふたと、取っ手のある胴。輪郭だけで、中は抜く。 */
    ICON_PAINT_ARCHIVE
};

#endif
