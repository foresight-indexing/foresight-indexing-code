#define CACHE_TYPE CacheTcam

#include "kvp_cache.p4"

Pipeline(IngressParser(),
    Ingress(),
    IngressDeparser(),
    EgressParser(),
    Egress(),
    EgressDeparser()
) pipe;

Switch(pipe) main;
