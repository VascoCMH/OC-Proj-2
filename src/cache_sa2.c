/* STUDENT FILE: Part 2 - Two-way set-associative cache.
 * Implement only this mode here; cache.c supplies initialization/dispatch.
 * Keep helpers static and in this file. Do not call another student module.
 * Record CPU and lookup events through stats_record(). Memory transfers
 * record their own events automatically; never record those twice.
 */
#include "cache_impl.h"
#include "memory.h"
#include "stats.h"

uint8_t sa2_read(Cache *cache, uint32_t address)
{
    uint32_t block_number = address / BLOCK_SIZE;
    uint32_t offset = address % BLOCK_SIZE;
    uint32_t num_sets = L1_LINES / 2; // 2-way set-associative cache
    uint32_t set_index = block_number % num_sets;
    uint32_t tag = block_number / num_sets;

    stats_record(EVENT_CPU_READ);

    // looks at the possible ways in the set
    L1Line *way0 = &cache->l1[2 * set_index];
    L1Line *way1 = &cache->l1[2 * set_index + 1];

    // if hit in way0
    if (way0->valid && way0->tag == tag) {
        stats_record(EVENT_L1_HIT);
        way0->last_used = ++cache->clock;
        return way0->data[offset];
    }

    // if hit in way1
    if (way1->valid && way1->tag == tag) {
        stats_record(EVENT_L1_HIT);
        way1->last_used = ++cache->clock;
        return way1->data[offset];
    }

    // miss
    stats_record(EVENT_L1_MISS);

    // select victim line
    L1Line *line;
    if (!way0->valid) {
        line = way0;
    }
    else if (!way1->valid) {
        line = way1;
    }
    else if (way0->last_used < way1->last_used) {
        line = way0;
    }
    else {
        line = way1;
    }

    // if old line is dirty
    if (line->valid && line->dirty) {
        // calculate the old address based on the tag and set index
        uint32_t old_addr = (line->tag * num_sets + set_index) * BLOCK_SIZE;
        memory_write_block(old_addr, line->data);
    }

    // read the new block into the selected line
    memory_read_block(block_number * BLOCK_SIZE, line->data);
    line->valid = true;
    line->dirty = false;
    line->tag = tag;
    line->last_used = ++cache->clock;

    // return address
    return line->data[offset];
}

void sa2_write(Cache *cache, uint32_t address, uint8_t value)
{
    uint32_t block_number = address / BLOCK_SIZE;
    uint32_t offset = address % BLOCK_SIZE;
    uint32_t num_sets = L1_LINES / 2; // 2-way set-associative cache
    uint32_t set_index = block_number % num_sets;
    uint32_t tag = block_number / num_sets;

    stats_record(EVENT_CPU_WRITE);

    // looks at the possible ways in the set
    L1Line *way0 = &cache->l1[2 * set_index];
    L1Line *way1 = &cache->l1[2 * set_index + 1];

    // if hit in way0
    if (way0->valid && way0->tag == tag) {
        stats_record(EVENT_L1_HIT);
        way0->last_used = ++cache->clock;
        way0->data[offset] = value;
        way0->dirty = true;
        return;
    }

    // if hit in way1
    if (way1->valid && way1->tag == tag) {
        stats_record(EVENT_L1_HIT);
        way1->last_used = ++cache->clock;
        way1->data[offset] = value;
        way1->dirty = true;
        return;
    }

    // miss
    stats_record(EVENT_L1_MISS);

    // select victim line
    L1Line *line;
    if (!way0->valid) {
        line = way0;
    }
    else if (!way1->valid) {
        line = way1;
    }
    else if (way0->last_used < way1->last_used) {
        line = way0;
    }
    else {
        line = way1;
    }

    // if old line is dirty
    if (line->valid && line->dirty) {
        // calculate the old address based on the tag and set index
        uint32_t old_addr = (line->tag * num_sets + set_index) * BLOCK_SIZE;
        memory_write_block(old_addr, line->data);
    }

    // read the new block into the selected line
    memory_read_block(block_number * BLOCK_SIZE, line->data);
    line->valid = true;
    line->dirty = true;
    line->data[offset] = value;
    line->tag = tag;
    line->last_used = ++cache->clock;
}

void sa2_flush(Cache *cache)
{
    uint32_t num_sets = L1_LINES / 2; // 2-way set-associative cache
    for (uint32_t s = 0; s < num_sets; s++) {
        for (uint32_t w = 0; w < 2; w++) {
            L1Line *line = &cache->l1[2 * s + w];
            if (line->valid && line->dirty) {
                // calculate the old address based on the tag and set index
                uint32_t old_addr = (line->tag * num_sets + s) * BLOCK_SIZE;
                memory_write_block(old_addr, line->data);
                line->dirty = false;
            }
        }
    }
}