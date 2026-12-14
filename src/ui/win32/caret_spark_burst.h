#ifndef NENEFOLIO_CARET_SPARK_BURST_H
#define NENEFOLIO_CARET_SPARK_BURST_H

#include "caret_point.h"

#include <stdint.h>

/* 粒の束 1 つ（1 打鍵ぶん・#1414 / ADR 0129）。生まれた所（本文の欄の中の画素）と、生まれてからの
 * ミリ秒。各メンバーは独立に読める値で、進めるのは note_pane_caret だけ。 */
struct caret_spark_burst
{
    struct caret_point origin;
    uint32_t serial;
    unsigned age;
    bool live;
};

#endif
