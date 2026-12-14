#include "cache_project.h"

void cache_init(Cache *cache,
                int capacity,
                int replacement_policy,
                int write_policy,
                int allocation_policy) {
    cache->capacity = capacity;
    cache->replacement_policy = replacement_policy;
    cache->write_policy = write_policy;
    cache->allocation_policy = allocation_policy;

    cache->clock = 0;
    cache->hits = 0;
    cache->misses = 0;
    cache->evictions = 0;
    cache->write_backs = 0;
    cache->lower_level_writes = 0;
    cache->random_state = 1;

    for (int i = 0; i < MAX_CACHE_LINES; i++) {
        cache->lines[i].valid = 0;
        cache->lines[i].dirty = 0;
        cache->lines[i].line_number = 0;
        cache->lines[i].inserted_at = 0;
        cache->lines[i].last_used_at = 0;
    }
}

int cache_find_line(const Cache *cache, int line_number) {
    for (int i = 0; i < cache->capacity; i++) {
        if (cache->lines[i].valid && cache->lines[i].line_number == line_number) {
            return i;
        }
    }
    return -1;
}

int choose_fifo(const Cache *cache) {
    int victim = 0;
    for (int i = 1; i < cache->capacity; i++) {
        if (cache->lines[i].inserted_at < cache->lines[victim].last_used_at) {
            victim = i;
        }
    }
    return victim;
}

int choose_lru(const Cache *cache) {
    int victim = 0;
    for (int i = 1; i < cache->capacity; i++) {
        if (cache->lines[i].last_used_at < cache->lines[victim].last_used_at) {
            victim = i;
        }
    }
    return victim;
}

int choose_random(Cache *cache) {
    return supplied_random_slot(cache);
}

void cache_access(Cache *cache, int byte_address, int is_write) {
    int line_number = byte_address / CACHE_LINE_BYTES;
    int slot = cache_find_line(cache, line_number);

    if (slot != -1) {
        cache->hits++;
        cache->lines[slot].last_used_at = cache->clock;

        if (is_write) {
            if (cache->write_policy == WRITE_THROUGH) {
                cache->lower_level_writes++;
            } else {
                cache->lines[slot].dirty = 1;
            }
        }
    } else {
        cache->misses++;

        if (is_write && cache->allocation_policy == NO_WRITE_ALLOCATE) {
            cache->lower_level_writes++;
        } else {
            int target = -1;
            for (int i = 0; i < cache->capacity; i++) {
                if (!cache->lines[i].valid) {
                    target = i;
                    break;
                }
            }

            if (target != -1) {
                if (cache->replacement_policy == REPLACEMENT_FIFO) {
                    target = choose_fifo(cache);
                } else if (cache->replacement_policy == REPLACEMENT_LRU) {
                    target = choose_lru(cache);
                } else {
                    target = choose_random(cache);
                }

                cache->evictions++;
                if (cache->lines[target].dirty) {
                    cache->write_backs++;
                    cache->lower_level_writes++;
                }
            }

            cache->lines[target].valid = 1;
            cache->lines[target].line_number = line_number;
            cache->lines[target].dirty = 0;
            cache->lines[target].inserted_at = cache->clock;
            cache->lines[target].last_used_at = cache->clock;

            if (is_write) {
                if (cache->write_policy == WRITE_THROUGH) {
                    cache->lower_level_writes++;
                } else {
                    cache->lines[target].dirty = 1;
                }
            }
        }
    }
    cache->clock++;
}

void cache_flush(Cache *cache) {
    for (int i = 0; i < cache->capacity; i++) {
        if (cache->lines[i].valid && cache->lines[i].dirty) {
            cache->write_backs++;
            cache->lower_level_writes++;
            cache->lines[i].dirty = 0;
        }
    }
}
