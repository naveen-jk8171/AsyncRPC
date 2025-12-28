cmake_minimum_required(VERSION 3.15)
project(AsyncRPCFramework)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 17)

find_package(gRPC CONFIG REQUIRED)
find_package(Protobuf CONFIG REQUIRED)

include_directories(generated)
include_directories(src)

add_executable(rpc_server 
    src/main.cpp 
    src/async_server.cpp
    src/backend.cpp
    generated/rpc.grpc.pb.cc
    generated/rpc.pb.cc
)

target_link_libraries(rpc_server
    PRIVATE
    gRPC::grpc++
    protobuf::libprotobuf
)

add_executable(rpc_client 
    src/client.cpp
    generated/rpc.grpc.pb.cc
    generated/rpc.pb.cc
)

target_link_libraries(rpc_client
    PRIVATE
    gRPC::grpc++
    protobuf::libprotobuf
)