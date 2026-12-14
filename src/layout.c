#include "cache_project.h"

int tile_size_bytes(void) {
    return (int)sizeof(Tile);
}

int tile_type_offset(void) {
    return 0;
}

int tile_values_offset(void) {
    return 2;
}

int tile_deltas_offset(void) {
    return tile_values_offset() + (int)(TILE_LANES * sizeof(short));
}

int tile_checksum_offset(void) {
    int end_of_deltas = tile_deltas_offset() + (int)(TILE_LANES * sizeof(short));
    int rem = end_of_deltas % (int)sizeof(short);
    return rem == 0 ? end_of_deltas : end_of_deltas + ((int)sizeof(int) - rem);
}

int tile_dirty_offset(void) {
    return tile_checksum_offset() + (int)sizeof(int);
}

long tile_byte_offset(int row, int column, int columns) {
    return ((long)row * columns + column) * tile_size_bytes();
}

long value_byte_offset(int row, int column, int lane, int columns) {
    return tile_byte_offset(row, column, columns) + tile_values_offset() + (long)lane * (long)sizeof(short);
}

long delta_byte_offset(int row, int column, int lane, int columns) {
    return tile_byte_offset(row, column, columns) + tile_deltas_offset() + (long)lane * (long)sizeof(short);
}

long checksum_byte_offset(int row, int column, int columns) {
    return tile_byte_offset(row, column, columns) + tile_checksum_offset();
}

long dirty_byte_offset(int row, int column, int columns) {
    return tile_byte_offset(row, column, columns) + tile_dirty_offset();
}
