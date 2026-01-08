#ifndef _CACHE_EMLPM_P4_
#define _CACHE_EMLPM_P4_

#define MSB (64 - 1)
#define EMLPM_TABLE(EMLEN, SIZE)                        \
    table emlpm_table_##EMLEN {                            \
        key = {                                         \
            hdr.kvp.key[MSB:(MSB-EMLEN+1)] : exact;     \
            hdr.kvp.key[(MSB-EMLEN):0]     : lpm;       \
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


control CacheEmLpm(inout ingress_header_t hdr) {
    action hit(bit<64> pointer) {
        hdr.kvp.pointer = pointer;
    }

    table fallback_lpm_table {                            
        key = {
            hdr.kvp.key : lpm;
        }
                                                        
        actions = {
            hit;
            NoAction;
        }
                                                        
        size = 7115;
        const default_action = NoAction;
    }

    EMLPM_TABLE(16, 7000)
    EMLPM_TABLE(18, 45556)
    EMLPM_TABLE(20, 33091)
    EMLPM_TABLE(24, 2971)
    EMLPM_TABLE(32, 9)
    EMLPM_TABLE(40, 1551)
    EMLPM_TABLE(60, 4681)
    EMLPM_TABLE(62, 43768)

    apply {
        fallback_lpm_table.apply();
        emlpm_table_16.apply();
        emlpm_table_18.apply();
        emlpm_table_20.apply();
        emlpm_table_24.apply();
        emlpm_table_32.apply();
        emlpm_table_40.apply();
        emlpm_table_60.apply();
        emlpm_table_62.apply();
    }
}

#endif
