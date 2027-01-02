#ifndef NENEFOLIO_WINDOW_ZONE_EDGES_H
#define NENEFOLIO_WINDOW_ZONE_EDGES_H
/* Edges in twelfths of a work area. Adjacent zones share the same edge. */
struct window_zone_edges
{
    unsigned char left;
    unsigned char top;
    unsigned char right;
    unsigned char bottom;
};
#endif
