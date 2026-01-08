#define CACHE_TYPE CacheSram

#include "kvp_cache.p4"

Pipeline(IngressParser(),
    Ingress(),
    IngressDeparser(),
    EgressParser(),
    Egress(),
    EgressDeparser()
) pipe;

Switch(pipe) main;
