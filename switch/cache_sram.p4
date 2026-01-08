#ifndef _CACHE_SRAM_P4_
#define _CACHE_SRAM_P4_

#define MSB (64 - 1)
#define EM_TABLE(MATCHLEN, SIZE)                        \
    table em_table_##MATCHLEN {                         \
        key = {                                         \
            hdr.kvp.key[MSB:(MSB-MATCHLEN+1)] : exact;  \
        }                                               \
                                                        \
        actions = {                                     \
            hit;                                        \
            NoAction;                                   \
        }                                               \
                                                        \
        size = SIZE;                                    \
        const default_action = NoAction;                \
    }


control CacheSram(inout ingress_header_t hdr) {
    action hit(bit<64> pointer) {
        hdr.kvp.pointer = pointer;
    }

    // Exact match tables
    EM_TABLE(16, 38976)
    EM_TABLE(18, 74228)
    EM_TABLE(20, 57970)
    EM_TABLE(24, 104000)
    EM_TABLE(32, 126093)
    EM_TABLE(40, 576)
    EM_TABLE(60, 18794)
    EM_TABLE(62, 12392)
    EM_TABLE(64, 50180)

    apply {
        em_table_16.apply();
        em_table_18.apply();
        em_table_20.apply();
        em_table_24.apply();
        em_table_32.apply();
        em_table_40.apply();
        em_table_60.apply();
        em_table_62.apply();
        em_table_64.apply();
    }
}

#endif
