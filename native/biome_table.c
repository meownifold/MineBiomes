#include "biome_table.h"
#include "cubiomes_profile.h"
#include <stddef.h>
#include "biome_table_26_3.h"

static int interval(uint64_t node, int axis)
{
    return (node >> (8*axis)) & 0xff;
}

/* A partial final subtree uses the largest stride that still fits. A valid
 * layout has a zero at leaf depth, and a positive stride at internal nodes. */
static int child_depth(const CvBiomeTable *table, int index, int depth)
{
    while (table->steps[depth] >= table->node_count - index)
        depth++;
    return depth;
}

static int validate_intervals(const CvBiomeTable *table, int index, int parent)
{
    uint64_t node = table->nodes[index];
    for (int axis = 0; axis < 6; axis++) {
        int pair = interval(node, axis);
        if (pair >= table->param_count)
            return 0;
        if (parent > 0) {
            int outer = interval(table->nodes[parent], axis);
            if (table->params[2*pair] < table->params[2*outer] ||
                table->params[2*pair+1] > table->params[2*outer+1])
                return 0;
        }
    }
    return 1;
}

static int validate_node(const CvBiomeTable *table, int index, int depth, int parent, int *next)
{
    /* The next expected preorder index also rejects cycles, shared children,
     * skipped slots and overlap without an allocation proportional to depth. */
    if (index != *next || depth >= table->step_count || !validate_intervals(table, index, parent))
        return 0;
    (*next)++;
    uint64_t node = table->nodes[index];
    if (table->steps[depth] == 0)
        return (node >> 56) == 0xff;
    int first = (int)(node >> 48);
    if (first != index + 1 || first >= table->node_count)
        return 0;
    depth = child_depth(table, index, depth);
    int step = table->steps[depth];
    if (step == 0)
        return 0;
    int child = first;
    for (int i = 0; i < table->order && child < table->node_count; i++, child += step) {
        if (!validate_node(table, child, depth+1, index, next))
            return 0;
    }
    return 1;
}

static int subtree_end(const uint64_t *nodes, int index)
{
    return (nodes[index] >> 56) == 0xff ? index + 1 : (int)(nodes[index] >> 48);
}

static int validate_subtree(const CvBiomeTable *table, int index, int parent, int limit, int depth)
{
    if (depth >= 16 || !validate_intervals(table, index, parent))
        return 0;
    int end = subtree_end(table->nodes, index);
    if (end <= index || end > limit)
        return 0;
    if (table->nodes[index] >> 56 == 0xff)
        return end;
    if (end <= index + 1)
        return 0;
    for (int child = index + 1; child < end; ) {
        child = validate_subtree(table, child, index, end, depth + 1);
        if (!child)
            return 0;
    }
    return end;
}

int cv_table_valid(const CvBiomeTable *table)
{
    if (!table->params || !table->nodes ||
        table->param_count < 1 || table->param_count > 256 ||
        table->node_count < 1 || table->node_count > 0xff00)
        return 0;
    for (int i = 0; i < table->param_count; i++) {
        int low = table->params[2*i], high = table->params[2*i+1];
        if (low > high || low < -1000000 || high > 1000000)
            return 0;
    }
    if (table->order == CV_BIOME_TABLE_SUBTREE_END)
        return !table->step_count && validate_subtree(table, 0, -1, table->node_count, 0) == table->node_count;
    if (!table->steps || table->order < 2 || table->order > 16 ||
        table->step_count < 1 || table->step_count > 16 || table->steps[table->step_count-1] != 0)
        return 0;
    for (int i = table->step_count-2; i >= 0; i--) {
        if (table->steps[i] != (int64_t)table->steps[i+1]*table->order + 1)
            return 0;
    }
    int next = 0;
    return validate_node(table, 0, 0, -1, &next) && next == table->node_count;
}

static uint64_t distance(const int *parameters, const int64_t climate[6], uint64_t node)
{
    uint64_t total = 0;
    for (int axis = 0; axis < 6; axis++) {
        const int *range = parameters + 2*interval(node, axis);
        int64_t q = climate[axis];
        uint64_t d = q < range[0] ? range[0]-q : q > range[1] ? q-range[1] : 0;
        total += d*d;
    }
    return total;
}

static void nearest(const CvBiomeTable *table, const int64_t climate[6], int index,
    int depth, uint64_t *best_distance, int *best)
{
    depth = child_depth(table, index, depth);
    int step = table->steps[depth];
    int child = (int)(table->nodes[index] >> 48);
    for (int i = 0; i < table->order && child < table->node_count; i++, child += step) {
        uint64_t d = distance(table->params, climate, table->nodes[child]);
        if (d >= *best_distance)
            continue;
        if (table->nodes[child] >> 56 == 0xff) {
            *best_distance = d;
            *best = child;
        } else {
            nearest(table, climate, child, depth+1, best_distance, best);
        }
    }
}

static void nearest_subtree(const CvBiomeTable *table, const int64_t climate[6], int first, int end,
    uint64_t *best_distance, int *best)
{
    for (int child = first; child < end && *best_distance; ) {
        uint64_t node = table->nodes[child];
        int next = subtree_end(table->nodes, child);
        uint64_t d = distance(table->params, climate, node);
        if (d < *best_distance) {
            if (node >> 56 == 0xff) {
                *best_distance = d;
                *best = child;
            } else {
                nearest_subtree(table, climate, child + 1, next, best_distance, best);
            }
        }
        child = next;
    }
}

int cv_table_biome(const CvBiomeTable *table, const int64_t climate[6], int *cursor)
{
    int best = cursor ? *cursor : -1;
    uint64_t best_distance = best >= 0 ? distance(table->params, climate, table->nodes[best]) : UINT64_MAX;
    if (table->node_count == 1)
        best = 0;
    else if (table->order == CV_BIOME_TABLE_SUBTREE_END)
        nearest_subtree(table, climate, 1, table->node_count, &best_distance, &best);
    else
        nearest(table, climate, 0, 0, &best_distance, &best);
    if (cursor)
        *cursor = best;
    return (table->nodes[best] >> 48) & 0xff;
}

static const CvBiomeTable release263 = {
    CV_BIOME_TABLE_SUBTREE_END, NULL, 0,
    release263_parameters, sizeof(release263_parameters)/sizeof(*release263_parameters)/2,
    release263_nodes, sizeof(release263_nodes)/sizeof(*release263_nodes)
};

int cv_release_26_3_biome(const int64_t climate[6])
{
    return cv_table_biome(&release263, climate, NULL);
}

int cv_release_26_3_has_biome(int id)
{
    for (size_t i = 0; i < sizeof(release263_nodes)/sizeof(*release263_nodes); ++i)
        if ((release263_nodes[i] >> 48) == (unsigned)(0xff00 | id))
            return 1;
    return 0;
}
