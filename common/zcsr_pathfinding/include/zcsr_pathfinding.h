#ifndef ZCSR_PATHFINDING_H
#define ZCSR_PATHFINDING_H
/* zcsr_tools / common / pathfinding
 * General graph pathfinding: A* / Dijkstra. The caller supplies the graph,
 * workspace and output buffer. This module allocates no memory, does not own
 * nodes and knows no specific game semantics.
 * 通用图寻路：A* / Dijkstra。调用方提供图、工作区和输出缓冲。
 * 本模块不分配内存，不拥有节点，不知道任何具体游戏语义。 */
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZCSR_PATHFINDING_NODE_NONE UINT32_MAX

typedef enum {
    ZCSR_PATHFINDING_RESULT_FOUND = 0,
    ZCSR_PATHFINDING_RESULT_NO_PATH = 1,
    ZCSR_PATHFINDING_RESULT_INVALID_ARGUMENT = 2,
    ZCSR_PATHFINDING_RESULT_OUTPUT_TOO_SMALL = 3
} zcsr_pathfinding_result;

/* The graph uses a compressed adjacency list:
 * neighbor_offsets has length node_count + 1 and neighbor_offsets[0] must be 0;
 * neighbor_indices and neighbor_costs have length neighbor_offsets[node_count].
 * neighbor_costs may be NULL; then every edge costs 1.0.
 * 图使用压缩邻接表：neighbor_offsets 长度 node_count + 1，
 * neighbor_offsets[0] 必须为 0；neighbor_indices 与 neighbor_costs 的长度是
 * neighbor_offsets[node_count]。neighbor_costs 可以为 NULL，此时每条边代价为 1.0。 */
typedef struct {
    uint32_t node_count;
    const uint32_t* neighbor_offsets;
    const uint32_t* neighbor_indices;
    const float* neighbor_costs;
} zcsr_pathfinding_graph;

/* The estimate callback returns the heuristic from node_index to goal_index.
 * It may be NULL; Dijkstra is used when NULL. The caller must ensure the
 * heuristic is admissible.
 * 估算函数返回从 node_index 到 goal_index 的启发值。
 * 允许为 NULL；为 NULL 时使用 Dijkstra。调用方负责保证启发值可采纳。 */
typedef float (*zcsr_pathfinding_estimate_function)(
    uint32_t node_index,
    uint32_t goal_index,
    void* user_data);

/* All workspace arrays are supplied by the caller and have length node_count:
 * closed        marks visited nodes, 0/1
 * parent        parent node, ZCSR_PATHFINDING_NODE_NONE means no parent
 * cost          current cost from the start to the node
 * estimate      heuristic from the node to the goal
 * open_heap     binary heap of the A* open list
 * open_position node's position in open_heap; ZCSR_PATHFINDING_NODE_NONE means not in the heap
 * open_heap_capacity must be >= node_count.
 * 工作区全部由调用方提供，长度均为 node_count：closed 标记已访问节点，
 * parent 是父节点，cost 是当前代价，estimate 是启发值，open_heap 是 A* 开放列表
 * 二叉堆，open_position 是节点在堆中的位置，open_heap_capacity 必须 >= node_count。 */
typedef struct {
    uint8_t* closed;
    uint32_t* parent;
    float* cost;
    float* estimate;
    uint32_t* open_heap;
    uint32_t* open_position;
    uint32_t open_heap_capacity;
} zcsr_pathfinding_workspace;

/* Find the path from start_node to goal_node.
 * out_path is written with node indices in start-to-goal order; out_path may
 * be NULL. Whether or not a path is found, out_path_length receives the actual
 * path length; on insufficient capacity it returns OUTPUT_TOO_SMALL and keeps
 * the actual length so the caller can resize and retry. */
zcsr_pathfinding_result zcsr_pathfinding_find_path(
    const zcsr_pathfinding_graph* graph,
    zcsr_pathfinding_workspace* workspace,
    uint32_t start_node,
    uint32_t goal_node,
    zcsr_pathfinding_estimate_function estimate_function,
    void* estimate_user_data,
    uint32_t* out_path,
    uint32_t out_path_capacity,
    uint32_t* out_path_length);

/* Grid specialization: four-neighbor, nonzero blocked means blocked,
 * cell_costs may be NULL (default 1). Workspace arrays all have length
 * width * height; open_heap_capacity must be >= the cell count.
 * This module knows grid adjacency but not a specific game's map, unit or
 * goal semantics. */
typedef struct {
    uint8_t* closed;
    uint32_t* parent;
    float* cost;
    float* estimate;
    uint32_t* open_heap;
    uint32_t* open_position;
    uint32_t open_heap_capacity;
} zcsr_pathfinding_grid_workspace;

zcsr_pathfinding_result zcsr_pathfinding_find_grid_path(
    uint32_t width,
    uint32_t height,
    const uint8_t* blocked,
    const float* cell_costs,
    zcsr_pathfinding_grid_workspace* workspace,
    uint32_t start_x,
    uint32_t start_y,
    uint32_t goal_x,
    uint32_t goal_y,
    uint32_t* out_path,
    uint32_t out_path_capacity,
    uint32_t* out_path_length);

#ifdef __cplusplus
}
#endif

#endif /* ZCSR_PATHFINDING_H */
