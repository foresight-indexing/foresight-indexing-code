#ifndef _CACHE_TCAM_P4_
#define _CACHE_TCAM_P4_

#define LPM_TABLE_SIZE 73000

control CacheTcam(inout ingress_header_t hdr) {
    action lpm_hit(bit<64> pointer) {
        hdr.kvp.pointer = pointer;
    }

    table cache_tcam {
        key = {
            hdr.kvp.key : lpm;
        }

        actions = {
            lpm_hit;
            NoAction;
        }

        size = LPM_TABLE_SIZE;
        const default_action = NoAction;
    }

    apply {
        cache_tcam.apply();
    }
}

#endif
