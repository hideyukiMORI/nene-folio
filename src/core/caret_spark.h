#ifndef NENEFOLIO_CARET_SPARK_H
#define NENEFOLIO_CARET_SPARK_H

/* 粒 1 つの、ある時点の姿（#1414 / ADR 0129）。dx・dy は生まれた所からの画素、size は 1 辺、
 * alpha は 0〜1。各メンバーは独立に読める値（C-003 の例外）。 */
struct caret_spark
{
    float dx;
    float dy;
    float size;
    float alpha;
    bool tinted; /* 2 つ目の色 */
};

#endif
