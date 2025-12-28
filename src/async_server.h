#pragma once

#include <string>
#include <memory>
#include <grpcpp/grpcpp.h>
#include "rpc.grpc.pb.h"
#include "state_machine.h"

using grpc::Server;
using grpc::ServerCompletionQueue;
using async_rpc::RPCService;

class AsyncServer {
public:
    AsyncServer(StateMachine* backend, std::string server_address = "0.0.0.0:50051");
    ~AsyncServer();
    void Run();
private:
    void HandleRpcs();

    std::string server_address_;
    StateMachine* backend_;
    RPCService::AsyncService service_;
    std::unique_ptr<ServerCompletionQueue> cq_;
    std::unique_ptr<Server> server_;
};