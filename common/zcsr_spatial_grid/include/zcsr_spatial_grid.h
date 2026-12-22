#ifndef ZCSR_SPATIAL_GRID_H
#define ZCSR_SPATIAL_GRID_H

/* zcsr_tools / common / spatial_grid
 * Broadphase over a general uniform grid: index AABBs into the grid and
 * support point/AABB candidate queries. It produces spatial candidates
 * only; it does not resolve collisions, select targets or compute damage,
 * and all storage is supplied by the caller. This module allocates no memory.
 * 通用均匀网格 broadphase：把 AABB 索引到网格，支持点/AABB 候选查询。
 * 只做空间候选，不判断碰撞、不选择目标、不计算伤害；所有存储由调用方提供。
 * 本模块不分配内存。 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_SPATIAL_GRID_INVALID UINT32_MAX

typedef void (*zcsr_spatial_grid_visit_fn)(uint32_t item, void* user_data);

typedef struct {
    uint32_t columns;
    uint32_t rows;
    float min_x;
    float min_y;
    float cell_width;
    float cell_height;

    uint32_t* cell_head;    /* columns * rows; linked-list head of each cell */
    uint32_t* link_item;    /* link_capacity; the item for each linked-list node */
    uint32_t* link_next;    /* link_capacity; next node */
    uint32_t link_capacity;
    uint32_t link_count;

    uint32_t* item_mark;    /* item_capacity; optional, used for cross-cell deduplication */
    uint32_t item_capacity;
    uint32_t query_stamp;
} zcsr_spatial_grid;

/* Initialize the grid. cell_head must have length columns * rows; init writes
 * INVALID to all of it. item_mark may be NULL; when supplied it must have
 * length item_capacity and is used for query deduplication. */
bool zcsr_spatial_grid_init(
    zcsr_spatial_grid* grid,
    uint32_t columns,
    uint32_t rows,
    float min_x,
    float min_y,
    float cell_width,
    float cell_height,
    uint32_t* cell_head,
    uint32_t* link_item,
    uint32_t* link_next,
    uint32_t link_capacity,
    uint32_t* item_mark,
    uint32_t item_capacity);

/* Index one AABB into every cell it covers. item is the caller's opaque
 * index. If link capacity is insufficient, returns false and writes no node. */
bool zcsr_spatial_grid_insert_aabb(
    zcsr_spatial_grid* grid,
    uint32_t item,
    float x,
    float y,
    float width,
    float height);

/* Query candidate items whose covered cells intersect a point or AABB.
 * Returns the number of visited items; when the same item spans multiple
 * cells, it is deduplicated only when item_mark is supplied.
 * visit may be NULL; then only the count is returned. */
uint32_t zcsr_spatial_grid_query_point(
    zcsr_spatial_grid* grid,
    float x,
    float y,
    zcsr_spatial_grid_visit_fn visit,
    void* user_data);

uint32_t zcsr_spatial_grid_query_aabb(
    zcsr_spatial_grid* grid,
    float x,
    float y,
    float width,
    float height,
    zcsr_spatial_grid_visit_fn visit,
    void* user_data);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_SPATIAL_GRID_H */
