/*
 * This file (kvp_cache.p4) must be included by another P4 source file with
 * pipeline initialzed and the macro CACHE_TYPE defined.
 * CACHE_TYPE can be one of CacheTcam, CacheSram, or CacheEmLpm.
 */

#ifndef _KVP_CACHE_P4_
#define _KVP_CACHE_P4_

#include <core.p4>
#include <tna.p4>

#include "headers.p4"
#include "cache_tcam.p4"
#include "cache_sram.p4"
#include "cache_emlpm.p4"

#define KVP_PORT 8899

struct ingress_metadata_t {}

parser IngressParser (packet_in pkt,
    out ingress_header_t hdr,
    out ingress_metadata_t metadata,
    out ingress_intrinsic_metadata_t ig_intr_md) {

    state start {
        pkt.extract(ig_intr_md);
        pkt.advance(PORT_METADATA_SIZE);
        transition parse_ethernet;
    }

    state parse_ethernet {
        pkt.extract(hdr.ethernet);
        transition select(hdr.ethernet.ether_type) {
            0x0800: parse_ipv4;
            default: accept;
        }
    }

    state parse_ipv4 {
        pkt.extract(hdr.ipv4);
        transition select(hdr.ipv4.protocol) {
            17: parse_udp;
            default: accept;
        }
    }

    state parse_udp {
        pkt.extract(hdr.udp);
        transition parse_kvp;
    }

    state parse_kvp {
        pkt.extract(hdr.kvp);
        transition accept;
    }
}

control Ingress(inout ingress_header_t hdr,
    inout ingress_metadata_t meta,
    in ingress_intrinsic_metadata_t ig_intr_md,
    in ingress_intrinsic_metadata_from_parser_t ig_prsr_md,
    inout ingress_intrinsic_metadata_for_deparser_t ig_dprsr_md,
    inout ingress_intrinsic_metadata_for_tm_t ig_tm_md) {

    action send(bit<9> port) {
        ig_tm_md.ucast_egress_port = port;
    }

    action drop() {
        ig_dprsr_md.drop_ctl = 1;
    }

    table send_table {
        key = {
            ig_intr_md.ingress_port : exact;
        }

        actions = {
            send;
            drop;
            NoAction;
        }

        size = 2;
        const default_action = NoAction;
    }

    CACHE_TYPE() kvp_cache;

    apply {
        send_table.apply();
        kvp_cache.apply(hdr);
    }
}

control IngressDeparser(packet_out pkt,
    inout ingress_header_t hdr,
    in ingress_metadata_t meta,
    in ingress_intrinsic_metadata_for_deparser_t ig_dprsr_md) {

    apply {
        pkt.emit(hdr);
    }
}

struct my_egress_headers_t {}

struct my_egress_metadata_t {}

parser EgressParser(
    packet_in pkt,
    out my_egress_headers_t hdr,
    out my_egress_metadata_t meta,
    out egress_intrinsic_metadata_t eg_intr_md) {
    /* This is a mandatory state, required by Tofino Architecture */
    state start {
        pkt.extract(eg_intr_md);
        transition accept;
    }
}

control Egress(
    inout my_egress_headers_t hdr,
    inout my_egress_metadata_t meta,
    in egress_intrinsic_metadata_t eg_intr_md,
    in egress_intrinsic_metadata_from_parser_t eg_prsr_md,
    inout egress_intrinsic_metadata_for_deparser_t eg_dprsr_md,
    inout egress_intrinsic_metadata_for_output_port_t eg_oport_md) {

    apply {}
}

control EgressDeparser(packet_out pkt,
    inout my_egress_headers_t hdr,
    in my_egress_metadata_t meta,
    in egress_intrinsic_metadata_for_deparser_t eg_dprsr_md) {
        
    apply {
          pkt.emit(hdr);
    }
}

#endif
