#ifndef NENEFOLIO_REQUEST_PROMPT_WORDING_H
#define NENEFOLIO_REQUEST_PROMPT_WORDING_H
#include "request_prompt_choice.h"
#include "ui_text.h"
/* #1365: 面で聞くことごとの文言と、上から 3 つの釦の答え（request_prompt.c の表だけが使う）。 */
struct request_prompt_wording
{
    enum ui_text title;
    enum ui_text message;
    enum ui_text labels[3];
    enum ui_text explanations[3];
    enum request_prompt_choice answers[3];
};
#endif
