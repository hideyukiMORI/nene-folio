/* 復旧記録に書く、OS が取得した識別子（ADR0022 の決定 5）。文字列は呼び出しの間だけ借りる。
 * history は元の履歴が無ければ空。companion の 2 つは、意図が付いて行くノート（アーカイブ）を
 * 持つときだけ使い、持たない意図では空にする（#1551 / ADR0137 の決定 13）。 */
#ifndef NENEFOLIO_RENAME_JOURNAL_IDS_H
#define NENEFOLIO_RENAME_JOURNAL_IDS_H
struct rename_journal_ids
{
    const char *_Nonnull file;
    const char *_Nonnull history;
    const char *_Nonnull companion_file;
    const char *_Nonnull companion_history;
};
#endif
