/* 登録表の操作が受ける引数の種類（ADR 0026 の決定 8）。
 * takes_name() の真偽を一般化したもの。登録表の行がすべて値を書く（欠けると
 * -Wmissing-field-initializers\n * でコンパイルが落ちる・#1517）。 */
#ifndef NENEFOLIO_FOLIO_ARGUMENT_KIND_H
#define NENEFOLIO_FOLIO_ARGUMENT_KIND_H

enum folio_argument_kind : unsigned char
{
    FOLIO_ARGUMENT_NONE,   /* 引数を取らない。余計な語があれば操作として解けない */
    FOLIO_ARGUMENT_NAME,   /* 名前（ノートかカテゴリ。空白を保ち名前型で検証・ADR 0020） */
    FOLIO_ARGUMENT_OPTION, /* 設定の語（空白で切った 1 語の完全一致・folio_command_parse_option） */
    /* `/パターン/置換/[g]`（区切りで分ける・folio_command_parse_substitute・ADR 0028 の決定 8(b)）
     */
    FOLIO_ARGUMENT_SUBSTITUTE
};

#endif
