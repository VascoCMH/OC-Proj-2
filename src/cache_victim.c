/* STUDENT FILE: Part 3 - Direct-mapped L1 plus victim cache.
 * Implement only this mode here; cache.c supplies initialization/dispatch.
 * Keep helpers static and in this file. Do not call another student module.
 * Record CPU and lookup events through stats_record(). Memory transfers
 * record their own events automatically; never record those twice.
 */
#include "cache_impl.h"
#include "memory.h"
#include "stats.h"
#include <string.h>


uint8_t victim_read(Cache *cache, uint32_t address)
{
    uint32_t block_number = address / BLOCK_SIZE;
    uint32_t offset = address % BLOCK_SIZE;
    uint32_t index = block_number % L1_LINES;
    uint32_t tag = block_number / L1_LINES;
    
    stats_record(EVENT_CPU_READ);
    
    // Vé se esta em L1
    L1Line *line = &cache->l1[index];

    // Se estiver
    if (line->valid && line->tag == tag) {
        stats_record(EVENT_L1_HIT);
        return line->data[offset];
    }

    stats_record(EVENT_L1_MISS);

    for (unsigned i = 0; i < VICTIM_BLOCKS; i++) {
        VictimEntry *victim_line = &cache->victim[i];

        if (victim_line->valid && victim_line->block_number == block_number) {
            stats_record(EVENT_VICTIM_HIT);

            if (line->valid) {
                // 1. Guardas o que estava na cache principal numa variavel
                L1Line old = *line;
                // 2. Colocas em L1 o que estava na cache de victim
                memcpy(line->data, victim_line->data, BLOCK_SIZE);
                line->tag = tag;
                line->dirty = victim_line->dirty;

                // 3. Colocas na cache victim o que estava em L1
                memcpy(victim_line->data, old.data, BLOCK_SIZE);
                victim_line->block_number = old.tag * L1_LINES + index;
                victim_line->dirty = old.dirty;
                victim_line->last_used = ++cache->clock; 

                return line->data[offset];
            } else {
                /* L1 inválida: sobe o bloco e invalida a entrada da victim */
                memcpy(line->data, victim_line->data, BLOCK_SIZE);
                line->tag = tag;
                line->dirty = victim_line->dirty;
                line->valid = true;
                victim_line->valid = false;
            }
            return line->data[offset];
        }
    }

    stats_record(EVENT_VICTIM_MISS);


    if (line->valid) {
        /* 1. escolher a entrada: primeira inválida, senão a LRU */
        unsigned chosen = 0;
        for (unsigned i = 0; i < VICTIM_BLOCKS; i++) {
            if (!cache->victim[i].valid) { chosen = i; break; }
            if (cache->victim[i].last_used < cache->victim[chosen].last_used)
                chosen = i;
        }
        VictimEntry *e = &cache->victim[chosen];

        /* 2. se a entrada expulsa for dirty, essa sim vai para a memória */
        if (e->valid && e->dirty)
            memory_write_block(e->block_number * BLOCK_SIZE, e->data);

        /* 3. o bloco antigo da L1 desce para a victim (sem ir à memória) */
        e->valid = true;
        e->dirty = line->dirty;
        e->block_number = line->tag * L1_LINES + index;
        memcpy(e->data, line->data, BLOCK_SIZE);
        e->last_used = ++cache->clock;
    }


    memory_read_block(block_number * BLOCK_SIZE, line->data);
    line->valid = true;
    line->dirty = false;
    line->tag = tag;

    // return address
    return line->data[offset]; 
}

void victim_write(Cache *cache, uint32_t address, uint8_t value)
{
    uint32_t block_number = address / BLOCK_SIZE;
    uint32_t offset = address % BLOCK_SIZE;
    uint32_t index = block_number % L1_LINES;
    uint32_t tag = block_number / L1_LINES;
    
    stats_record(EVENT_CPU_WRITE);
    
    // Vé se esta em L1
    L1Line *line = &cache->l1[index];

    // Se estiver
    if (line->valid && line->tag == tag) {
        stats_record(EVENT_L1_HIT);
        line->data[offset]=value;
        line->dirty = true;
        return;
    }

    stats_record(EVENT_L1_MISS);

    for (unsigned i = 0; i < VICTIM_BLOCKS; i++) {
        VictimEntry *victim_line = &cache->victim[i];

        if (victim_line->valid && victim_line->block_number == block_number) {
            stats_record(EVENT_VICTIM_HIT);

            if (line->valid) {
                // 1. Guardas o que estava na cache principal numa variavel
                L1Line old = *line;
                // 2. Colocas em L1 o que estava na cache de victim
                memcpy(line->data, victim_line->data, BLOCK_SIZE);
                line->tag = tag;
                line->dirty = victim_line->dirty;

                // 3. Colocas na cache victim o que estava em L1
                memcpy(victim_line->data, old.data, BLOCK_SIZE);
                victim_line->block_number = old.tag * L1_LINES + index;
                victim_line->dirty = old.dirty;
                victim_line->last_used = ++cache->clock; 

                line->data[offset]=value;
                line->dirty = true;
                return;
            } else {
                /* L1 inválida: sobe o bloco e invalida a entrada da victim */
                memcpy(line->data, victim_line->data, BLOCK_SIZE);
                line->tag = tag;
                line->dirty = victim_line->dirty;
                line->valid = true;
                victim_line->valid = false;
            }
            line->data[offset]=value;
            line->dirty = true;

            return;
        }
    }

    stats_record(EVENT_VICTIM_MISS);


    if (line->valid) {
        /* 1. escolher a entrada: primeira inválida, senão a LRU */
        unsigned chosen = 0;
        for (unsigned i = 0; i < VICTIM_BLOCKS; i++) {
            if (!cache->victim[i].valid) { chosen = i; break; }
            if (cache->victim[i].last_used < cache->victim[chosen].last_used)
                chosen = i;
        }
        VictimEntry *e = &cache->victim[chosen];

        /* 2. se a entrada expulsa for dirty, essa sim vai para a memória */
        if (e->valid && e->dirty)
            memory_write_block(e->block_number * BLOCK_SIZE, e->data);

        /* 3. o bloco antigo da L1 desce para a victim (sem ir à memória) */
        e->valid = true;
        e->dirty = line->dirty;
        e->block_number = line->tag * L1_LINES + index;
        memcpy(e->data, line->data, BLOCK_SIZE);
        e->last_used = ++cache->clock;
    }


    memory_read_block(block_number * BLOCK_SIZE, line->data);
    line->valid = true;
    line->tag = tag;

    // Escrever o valor no offset correto e marcar como dirty
    line->data[offset] = value;
    line->dirty = true;

}

void victim_flush(Cache *cache)
{
    /* 1. L1 primeiro, por ordem de índice */
    for (unsigned i = 0; i < L1_LINES; i++) {
        L1Line *line = &cache->l1[i];
        if (line->valid && line->dirty) {
            memory_write_block((line->tag * L1_LINES + i) * BLOCK_SIZE, line->data);
            line->dirty = false;
        }
    }

    /* 2. depois a victim, por ordem de índice */
    for (unsigned i = 0; i < VICTIM_BLOCKS; i++) {
        VictimEntry *e = &cache->victim[i];
        if (e->valid && e->dirty) {
            memory_write_block(e->block_number * BLOCK_SIZE, e->data);
            e->dirty = false;
        }
    }

}
