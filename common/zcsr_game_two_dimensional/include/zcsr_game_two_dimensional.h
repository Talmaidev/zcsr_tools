#ifndef ZCSR_GAME_TWO_DIMENSIONAL_H
#define ZCSR_GAME_TWO_DIMENSIONAL_H
/* zcsr_tools / common / game two dimensional
 * General 2D geometry: points, cells, fixed-capacity board coordinates and
 * an occupancy view stored by the caller. No tower defense, plant, zombie,
 * sunlight or other specific game semantics are included here. */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_GAME_TWO_DIMENSIONAL_MAXIMUM_ROWS 64u
#define ZCSR_GAME_TWO_DIMENSIONAL_MAXIMUM_COLUMNS 64u
#define ZCSR_GAME_TWO_DIMENSIONAL_EMPTY_KIND 0u

typedef struct {
    float x;
    float y;
} zcsr_game_two_dimensional_point;

typedef struct {
    uint32_t row;
    uint32_t column;
} zcsr_game_two_dimensional_cell;

/* Board: rows/columns are the cell counts, origin is the world coordinate of
 * the top-left corner, and cell is the size of one cell. occupied_kind is
 * supplied by the caller; the tools layer does not own memory; empty_kind is
 * defined by the caller. A 9×9 level then allocates only 81 cells instead of
 * carrying a fixed 64×64 occupancy table for every input conversion. */
typedef struct {
    uint32_t rows;
    uint32_t columns;
    float origin_x;
    float origin_y;
    float cell_width;
    float cell_height;
    uint32_t* occupied_kind;
    uint32_t occupied_stride;
    uint32_t empty_kind;
} zcsr_game_two_dimensional_grid;

/* Initialize the board and set its geometry; occupancy memory is not
 * allocated. Sizes beyond the fixed capacity are truncated to capacity. */
void zcsr_game_two_dimensional_grid_initialize(
    zcsr_game_two_dimensional_grid* grid,
    uint32_t rows,
    uint32_t columns,
    float origin_x,
    float origin_y,
    float cell_width,
    float cell_height);

/* Bind the caller-supplied occupancy array and clear rows × stride with
 * empty_kind. stride must be >= columns; when binding fails, the board can
 * still be used for coordinate conversion only. */
bool zcsr_game_two_dimensional_grid_bind_occupancy(
    zcsr_game_two_dimensional_grid* grid,
    uint32_t* occupied_kind,
    uint32_t occupied_stride,
    uint32_t empty_kind);

/* Whether a cell is inside the board. */
bool zcsr_game_two_dimensional_grid_is_inside(
    const zcsr_game_two_dimensional_grid* grid,
    uint32_t row,
    uint32_t column);

/* Which cell a world coordinate falls into; returns false when it lies left
 * of/above origin or outside the board. */
bool zcsr_game_two_dimensional_grid_world_to_cell(
    const zcsr_game_two_dimensional_grid* grid,
    float x,
    float y,
    zcsr_game_two_dimensional_cell* out_cell);

/* Get the world coordinate of a cell center. */
bool zcsr_game_two_dimensional_grid_cell_to_world_center(
    const zcsr_game_two_dimensional_grid* grid,
    uint32_t row,
    uint32_t column,
    zcsr_game_two_dimensional_point* out_point);

/* Read the occupancy kind; returns empty_kind when storage is not bound or
 * out of range. */
uint32_t zcsr_game_two_dimensional_grid_occupied_kind_at(
    const zcsr_game_two_dimensional_grid* grid,
    uint32_t row,
    uint32_t column);

/* Write an occupancy kind to an empty cell; returns false when not bound,
 * out of range, kind equals empty_kind, or already occupied. */
bool zcsr_game_two_dimensional_grid_try_occupy(
    zcsr_game_two_dimensional_grid* grid,
    uint32_t row,
    uint32_t column,
    uint32_t occupied_kind);

/* Clear occupancy; returns false when not bound, out of range, or already
 * empty. */
bool zcsr_game_two_dimensional_grid_release(
    zcsr_game_two_dimensional_grid* grid,
    uint32_t row,
    uint32_t column);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_GAME_TWO_DIMENSIONAL_H */
