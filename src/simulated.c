#include "cache_project.h"

void process_grid_optimized_simulated(Tile *grid,
                                      int rows,
                                      int columns,
                                      Cache *cache) {
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < columns; c++) {
            Tile *tile = &grid[(long)r * columns + c];
            int sum = 0;

            for (int lane = 0; lane < TILE_LANES; lane++) {
                cache_access(cache, (int)value_byte_offset(r, c, lane, columns), 0);
                short val = tile->values[lane];

                cache_access(cache, (int)delta_byte_offset(r, c, lane, columns), 0);
                short delta = tile->deltas[lane];

                short updated = (short) (val + delta);

                cache_access(cache, (int)value_byte_offset(r, c, lane, columns), 0);
                tile->values[lane] = updated;

                sum += updated;
            }

            cache_access(cache, (int)checksum_byte_offset(r, c, columns), 1);
            tile->checksum = sum;

            cache_access(cache, (int)dirty_byte_offset(r, c, columns), 1);
            tile->dirty = 1;
        }
    }
}

CacheChoice choose_cache_configuration(void) {
    CacheChoice choice;

    choice.replacement_policy = REPLACEMENT_LRU;
    choice.write_policy = WRITE_BACK;
    choice.allocation_policy = WRITE_ALLOCATE;
    return choice;
}
