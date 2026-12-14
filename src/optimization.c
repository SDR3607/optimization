#include "cache_project.h"

long process_grid_locality(Tile grid[][GRID_COLS], int rows) {
    long total = 0;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            Tile *tile = &grid[r][c];
            int sum = 0;

            for (int lane = 0; lane < TILE_LANES; lane++) {
                short updated = (short) (tile->values[lane] + tile->deltas[lane]);
                tile->values[lane] = updated;
                sum += updated;
            }
            tile->checksum = sum;
            tile->dirty = 1;
            total += sum;
        }
    }
    return total;
}

int sum_values_unrolled(const short values[TILE_LANES]) {
    int sum = 0;
    for (int lane = 0; lane < TILE_LANES; lane+=4) sum += values[lane] + values[lane + 1] + values[lane + 2] + values[lane + 3];
    return sum;
}

void add_values_simd(short values[TILE_LANES],
                     const short deltas[TILE_LANES]) {
    __m128i v = _mm_loadu_si128((const __m128i *) values);
    __m128i d = _mm_loadu_si128((const __m128i *) deltas);
    __m128i res = _mm_add_epi16(v, d);
    _mm_storeu_si128((__m128i *) values, res);

    for (int i =  8; i < TILE_LANES; i++) {
        values[i] = (short) (values[i] + deltas[i]);
    }
}

long process_grid_optimized(Tile grid[][GRID_COLS], int rows) {
    long total = 0;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            Tile *tile = &grid[r][c];

            add_values_simd(tile->values, tile->deltas);
            int sum = sum_values_unrolled(tile->values);

            tile->checksum = sum;
            tile->dirty = 1;
            total += sum;
        }
    }
    return total;
}
