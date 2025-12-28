#include "async_server.h"
#include "backend.h"

int main() {
    BackendLogic backend;
    AsyncServer server(&backend, "0.0.0.0:50051");
    server.Run();
    return 0;
}