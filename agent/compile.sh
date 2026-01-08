#!/bin/bash
SRC_DIR=./proto/
DST_DIR=./
CPP_DST_DIR=../server/include/agent_pb/
python3 -m grpc_tools.protoc -I=$SRC_DIR --python_out=$DST_DIR --pyi_out=$DST_DIR --grpc_python_out=$DST_DIR $SRC_DIR/agent.proto $SRC_DIR/bfruntime.proto $SRC_DIR/google/protobuf/any.proto $SRC_DIR/google/rpc/status.proto

protoc -I $SRC_DIR --cpp_out=$CPP_DST_DIR $SRC_DIR/agent.proto
protoc -I $SRC_DIR --grpc_out=$CPP_DST_DIR --plugin=protoc-gen-grpc=`which grpc_cpp_plugin` $SRC_DIR/agent.proto