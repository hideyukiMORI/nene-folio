#ifndef NENEFOLIO_REQUEST_PROMPT_KIND_H
#define NENEFOLIO_REQUEST_PROMPT_KIND_H
/* 同じ面で聞くこと（#1152・#1365）。どちらも、保存していない編集を前にして、どうするかを聞く。 */
enum request_prompt_kind : unsigned char
{
    REQUEST_PROMPT_OPEN,   /* 外から「このノートを開いて」の依頼が来た（#1152） */
    REQUEST_PROMPT_OUTSIDE /* 編集中のノートのファイルが外で変わった（#1365） */
};
#endif
