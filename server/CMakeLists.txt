cmake_minimum_required(VERSION 3.8)

project(server_main C CXX)

include(/home/lab1806/grpc/examples/cpp/cmake/common.cmake)

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBDPDK REQUIRED libdpdk)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Proto file
# get_filename_component(agent_proto "../../protos/helloworld.proto" ABSOLUTE)
# get_filename_component(agent_proto_path "${agent_proto}" PATH)

# Generated sources
set(agent_proto_srcs "./include/agent_pb/agent.pb.cc")
set(agent_proto_hdrs "./include/agent_pb/agent.pb.h")
set(hw_grpc_srcs "./include/agent_pb/agent.grpc.pb.cc")
set(hw_grpc_hdrs "./include/agent_pb/agent.grpc.pb.h")
# add_custom_command(
#       OUTPUT "${agent_proto_srcs}" "${agent_proto_hdrs}" "${hw_grpc_srcs}" "${hw_grpc_hdrs}"
#       COMMAND ${_PROTOBUF_PROTOC}
#       ARGS --grpc_out "${CMAKE_CURRENT_BINARY_DIR}"
#         --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
#         -I "${agent_proto_path}"
#         --plugin=protoc-gen-grpc="${_GRPC_CPP_PLUGIN_EXECUTABLE}"
#         "${agent_proto}"
#       DEPENDS "${agent_proto}")

# Include generated *.pb.h files
include_directories("${CMAKE_CURRENT_BINARY_DIR}")

include_directories(./include)

# agent_grpc_proto
add_library(agent_grpc_proto
  ${hw_grpc_srcs}
  ${hw_grpc_hdrs}
  ${agent_proto_srcs}
  ${agent_proto_hdrs})
target_link_libraries(agent_grpc_proto
  ${_REFLECTION}
  ${_GRPC_GRPCPP}
  ${_PROTOBUF_LIBPROTOBUF})

add_executable(server_main ./server_main.cpp ./server.h)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3")
target_compile_options(server_main PRIVATE ${LIBDPDK_CFLAGS})
target_link_libraries(server_main
  agent_grpc_proto
  ${LIBDPDK_LDFLAGS}
  ${_REFLECTION}
  ${_GRPC_GRPCPP}
  ${_PROTOBUF_LIBPROTOBUF})


# Targets greeter_[async_](client|server)
# foreach(_target
#   greeter_client greeter_server
#   greeter_callback_client greeter_callback_server
#   greeter_async_client greeter_async_client2 greeter_async_server)
#   add_executable(${_target} "${_target}.cc")
#   target_link_libraries(${_target}
#     agent_grpc_proto
#     absl::flags
#     absl::flags_parse
#     PkgConfig::dpdk
#     ${_REFLECTION}
#     ${_GRPC_GRPCPP}
#     ${_PROTOBUF_LIBPROTOBUF})
# endforeach()
