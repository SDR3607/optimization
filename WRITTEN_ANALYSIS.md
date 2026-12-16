# Cache and Optimization Analysis

Name: Shlomo Rosenberg

## 1. Struct layout

Under x86-64 alignment rules, each primitive type must start at a byte offset divisible by its size (`char` = 1, `short` = 2, `int` = 4), and the total struct size must be a multiple of its largest member's alignment (4 bytes) so that consecutive elements in an array remain aligned.

`Tile` occupies **60 bytes** total and contains three padding regions:

- **Byte 1 (1 byte of padding):** `type` (`char`) sits at offset 0. Because `values[12]` is an array of 2-byte `short`s, 1 byte of padding is inserted at offset 1 so `values` starts at offset 2 (a multiple of 2).
- **Bytes 50–51 (2 bytes of padding):** `values[12]` spans bytes 2–25 (24 bytes) and `deltas[12]` spans bytes 26–49 (24 bytes). Because `checksum` is a 4-byte `int`, 2 bytes of padding are inserted at offsets 50–51 so `checksum` starts at offset 52 (a multiple of 4).
- **Bytes 57–59 (3 bytes of tail padding):** `checksum` spans bytes 52–55 and `dirty` (`char`) sits at byte 56. Three bytes of tail padding are added at offsets 57–59 to bring the total size to 60 bytes (a multiple of 4), ensuring the next `Tile` in an array starts on a 4-byte boundary.
## 2. Policy report

Run:

```bash
make policy-report
```
```text
replacement,write policy,store-miss policy,hits,misses,evictions,write backs,lower writes,total cost
FIFO,write-through,write-allocate,21348,540,532,0,8064,452088
FIFO,write-through,no-write-allocate,21240,648,532,0,8064,457488
FIFO,write-back,write-allocate,21348,540,532,540,540,75888
FIFO,write-back,no-write-allocate,21240,648,532,540,648,86688
LRU,write-through,write-allocate,21348,540,532,0,8064,452088
LRU,write-through,no-write-allocate,21240,648,532,0,8064,457488
LRU,write-back,write-allocate,21348,540,532,540,540,75888
LRU,write-back,no-write-allocate,21240,648,532,540,648,86688
Random,write-through,write-allocate,21284,604,596,0,8064,455288
Random,write-through,no-write-allocate,21132,756,588,0,8064,462888
Random,write-back,write-allocate,21284,604,596,593,593,81738
Random,write-back,no-write-allocate,21132,756,588,587,747,97038
```

## 3. Replacement policy

I picked LRU (REPLACEMENT_LRU) in choose_cache_configuration. Paired with write-back and write-allocate, LRU got 21,348 hits, 540 misses, and 532 evictions for a total cost of 75,888. That tied FIFO exactly and beat random replacement, which had 21,284 hits, 604 misses, 596 evictions, and a cost of 81,738.

FIFO and LRU ended up with the exact same numbers because the optimized code makes one straight sequential pass through the grid. At any moment, the active working set is just the 1 or 2 cache lines holding the current tile, and once the loop finishes a cache line, it never goes back to it. That means the oldest line in the cache (what FIFO evicts) is always the same as the least recently used line (what LRU evicts). Random replacement does worse because it can randomly kick out a cache line that the current tile is still using, causing extra misses and evictions.
## 4. Write policy

Write-back did much better than write-through, cutting the total cost from 452,088 down to 75,888 (under LRU and write-allocate).

Every tile does 14 writes: 12 to values, 1 to checksum, and 1 to dirty. With write-through, all 14 writes go straight to lower memory immediately, which adds up to 8,064 lower-level writes and 0 write backs. With write-back, repeated writes to a line that is already in the cache just set its dirty bit without touching lower memory. All of those edits get combined and written out only once when the dirty line is evicted (532 evictions) or during the final flush at the end (the last 8 dirty lines), dropping lower-level writes from 8,064 down to 540 write backs and 540 lower-level writes.
## 5. Store-miss policy

Write-allocate beat no-write-allocate. Under LRU and write-back, write-allocate had 540 misses and a total cost of 75,888, compared to 648 misses and a cost of 86,688 for no-write-allocate.

Since each Tile is 60 bytes and a cache line is 64 bytes, tiles don't line up with cache line boundaries. A lot of the time, checksum or dirty at the end of a tile crosses into the next cache line, which hasn't been read yet. With write-allocate, that write miss brings the new line into the cache, so the write to dirty right after it and the start of the next tile both hit. With no-write-allocate, the write bypasses the cache (pushing lower-level writes from 540 to 648) and leaves the line out of the cache, so the program immediately takes another miss when it moves on to the next field or tile.
## 6. Program organization

The naive simulated version does three separate full passes over the grid (one to update values, one to compute checksum, and one to set dirty) and walks down columns instead of across rows. Because the grid's working set is much larger than the 8-line cache, any cache line loaded in Pass 1 gets evicted long before Pass 2 or Pass 3 comes back for it, which ruins temporal locality. Walking column by column also jumps across whole rows between tiles, so the program only uses a small piece of each 64-byte cache line before moving on, which ruins spatial locality.

My optimized version combines all three steps into a single row-major pass. Doing all 12 reads/writes of values, all 12 reads of deltas, and the writes to checksum and dirty while the tile is already in the cache (and summing the checksum in a local variable instead of re-reading values in a second pass) gives much better temporal locality. Stepping across columns (grid[r][c] to grid[r][c + 1]) accesses memory sequentially, so adjacent tiles share cache lines and take full advantage of spatial locality.
## 7. 2D traversal

C stores 2D arrays in row-major order, meaning all 64 tiles of row 0 sit back-to-back in memory, followed right away by row 1, and so on.

Moving to the next column (grid[r][c] to grid[r][c + 1]) only jumps forward by one Tile, or 60 bytes, so you either stay inside the same 64-byte cache line or step right into the next one. Moving to the next row while keeping the same column (grid[r][c] to grid[r + 1][c]) skips an entire row of 64 tiles, which is 64 * 60 = 3,840 bytes (60 cache lines away). That huge stride causes a cache miss on almost every step.
## 8. Loop unrolling

In a normal scalar loop over 12 elements, the loop-control work (incrementing the index, checking lane < 12, and taking the conditional branch) happens 12 times, once per element. In sum_values_unrolled, loop unrolling by 4 (lane += 4) only runs that increment, comparison, and branch 3 times total, cutting the loop-control overhead by a factor of 4.
## 9. SIMD

The 128-bit SSE2 instruction _mm_add_epi16 processes 8 short SIMD lanes at once (128 bits / 16 bits per short).

Since each tile has 12 lanes and 12 is not a multiple of 8, the last 4 lanes (indices 8 through 11) need to be handled with regular scalar C code. If you tried to do a second 128-bit load and store starting at index 8, it would read and overwrite 8 bytes past the end of values and corrupt the start of deltas.
## 10. Final benchmark

Paste your result from:

```bash
make benchmark
```

```text
Naive median:     0.027032 seconds
Optimized median: 0.003625 seconds
Improvement:      86.6%
PASS: performance target reached
```

Most of the 86.6% speedup (roughly 7.5x faster) comes from better memory locality. Switching from three column-major passes to a single row-major pass keeps the active tile's working set in L1 cache and lets the CPU's hardware prefetcher stream consecutive cache lines cleanly instead of constantly stalling on cache misses. The rest of the speedup comes from cutting down instruction overhead and doing more work per instruction: add_values_simd updates 8 short SIMD lanes in a single packed SSE2 instruction instead of 8 scalar additions, and sum_values_unrolled reduces the number of loop-control and branch instructions per tile.
## 11. Inlining tradeoff

No, inlining a small helper doesn't always make a program faster. The benefit is that it gets rid of function-call overhead (setting up arguments, call/ret instructions, stack frame work) and lets the compiler optimize the helper's body right inside the caller. The tradeoff is that copying the function's machine code into every place it gets called increases total code size. If that code bloat makes hot loops too big to fit nicely in the instruction cache, the extra instruction-cache misses can end up hurting performance more than the saved function-call overhead helped.