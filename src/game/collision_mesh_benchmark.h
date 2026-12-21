#ifndef COLLISION_MESH_BENCHMARK_H
#define COLLISION_MESH_BENCHMARK_H

// Releases temporary mesh storage before returning; only scalar results are retained.
void collision_mesh_benchmark_run(void);
void collision_mesh_benchmark_reset(void);
// Returns 1 for completed results; 0 draws status and permits the ordinary page to render.
int collision_mesh_benchmark_render(void);

#endif
