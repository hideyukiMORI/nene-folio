/* 履歴の 1 版の「いつ」の分かり方（#1419 / ADR 0130）。閉じた集合で、行の字面を選ぶ分岐に default
 * を 書かない（C-002）。 */
#ifndef NENEFOLIO_HISTORY_WHEN_H
#define NENEFOLIO_HISTORY_WHEN_H

enum history_when : unsigned char
{
    HISTORY_WHEN_UNKNOWN, /* 時刻を読めなかった。行は時刻なしで出す */
    HISTORY_WHEN_SAVED,   /* その版が保存された時刻（1 つ古い版が置き換えられた時刻） */
    HISTORY_WHEN_BEFORE   /* 保存の時刻は分からない。この時刻（置き換えられた時刻）より前 */
};

#endif
