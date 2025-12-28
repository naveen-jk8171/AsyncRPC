#include "async_server.h"
#include <iostream>
#include <thread>
#include <vector>

using namespace std;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::ServerAsyncResponseWriter;
using grpc::ServerAsyncReaderWriter;
using grpc::Status;
using async_rpc::sendMessage;
using async_rpc::replyMessage;
using async_rpc::streamRequest;
using async_rpc::streamReply;
using async_rpc::chatMessage;

class CallDataInterface {
public:
    virtual void Proceed(bool ok) = 0;
    virtual ~CallDataInterface() = default;
};

class CallData : public CallDataInterface {
    RPCService::AsyncService* service_;
    ServerCompletionQueue* cq_;
    ServerContext ctx_;
    sendMessage newMessage_;
    replyMessage reply_;
    grpc::ServerAsyncResponseWriter<replyMessage> responder_;
    StateMachine* backend_;
    enum CallStatus { CREATE, PROCESS, FINISH };
    CallStatus status_;

public:
    CallData(RPCService::AsyncService* service, ServerCompletionQueue* cq, StateMachine* backend)
        : service_(service), cq_(cq), responder_(&ctx_), backend_(backend), status_(CREATE) {
        Proceed(true);
    }

    void Proceed(bool ok) override {
        if (!ok && status_ != CREATE) { delete this; return; }
        if (status_ == CREATE) {
            status_ = PROCESS;
            service_->RequestSendMessage(&ctx_, &newMessage_, &responder_, cq_, cq_, this);
        } else if (status_ == PROCESS) {
            // Spawn next
            new CallData(service_, cq_, backend_);

            // Logic
            string result = backend_->ProcessMessage(newMessage_.message());
            
            reply_.set_message(result);
            reply_.set_received(true);
            status_ = FINISH;
            responder_.Finish(reply_, Status::OK, this);
        } else {
            delete this;
        }
    }
};

class StreamCallData : public CallDataInterface {
    RPCService::AsyncService* service_;
    ServerCompletionQueue* cq_;
    ServerContext ctx_;
    streamRequest request_;
    streamReply reply_;
    grpc::ServerAsyncWriter<streamReply> responder_;
    int current_count_;
    int max_count_;
    enum StreamStatus { CREATE, PROCESS, WRITING, FINISH };
    StreamStatus status_;

public:
    StreamCallData(RPCService::AsyncService* service, ServerCompletionQueue* cq)
        : service_(service), cq_(cq), responder_(&ctx_), status_(CREATE), current_count_(0), max_count_(5) {
        Proceed(true);
    }

    void Proceed(bool ok) override {
        if (!ok && status_ != CREATE) { delete this; return; }
        if (status_ == CREATE) {
            status_ = PROCESS;
            service_->RequestStreamNumbers(&ctx_, &request_, &responder_, cq_, cq_, this);
        } else if (status_ == PROCESS) {
            new StreamCallData(service_, cq_);
            current_count_ = request_.start();
            status_ = WRITING;
            reply_.set_current_number(current_count_);
            responder_.Write(reply_, this);
        } else if (status_ == WRITING) {
            current_count_++;
            if (current_count_ < request_.start() + max_count_) {
                reply_.set_current_number(current_count_);
                responder_.Write(reply_, this);
            } else {
                status_ = FINISH;
                responder_.Finish(Status::OK, this);
            }
        } else {
            delete this;
        }
    }
};

class ChatCallData : public CallDataInterface {
    RPCService::AsyncService* service_;
    ServerCompletionQueue* cq_;
    ServerContext ctx_;
    chatMessage request_;
    chatMessage reply_;
    grpc::ServerAsyncReaderWriter<chatMessage, chatMessage> stream_;
    enum ChatStatus { CREATE, PROCESS, READING, WRITING, FINISH };
    ChatStatus status_;

public:
    ChatCallData(RPCService::AsyncService* service, ServerCompletionQueue* cq)
        : service_(service), cq_(cq), stream_(&ctx_), status_(CREATE) {
        Proceed(true);
    }

    void Proceed(bool ok) override {
        if (!ok && status_ != CREATE && status_ != READING) { delete this; return; }

        if (status_ == CREATE) {
            status_ = PROCESS;
            service_->RequestChatService(&ctx_, &stream_, cq_, cq_, this);
        } else if (status_ == PROCESS) {
            new ChatCallData(service_, cq_);
            status_ = READING;
            stream_.Read(&request_, this);
        } else if (status_ == READING) {
            if (!ok) {
                status_ = FINISH;
                stream_.Finish(Status::OK, this);
                return;
            }
            this_thread::sleep_for(chrono::seconds(1));
            cout << "Async Chat: " << request_.text() << endl;
            reply_.set_text("Server Heard: " + request_.text());
            status_ = WRITING;
            stream_.Write(reply_, this);
        } else if (status_ == WRITING) {
            status_ = READING;
            stream_.Read(&request_, this);
        } else {
            delete this;
        }
    }
};

AsyncServer::AsyncServer(StateMachine* backend, string server_address) 
    : backend_(backend), server_address_(server_address) {}

AsyncServer::~AsyncServer() {
    server_->Shutdown();
    cq_->Shutdown();
}

void AsyncServer::Run() {
    ServerBuilder builder;
    builder.AddListeningPort(server_address_, grpc::InsecureServerCredentials());
    builder.RegisterService(&service_);
    cq_ = builder.AddCompletionQueue();
    server_ = builder.BuildAndStart();
    cout << "Raft Server listening on " << server_address_ << endl;
    int num_threads = 8;
    vector<thread> thread_pool;
    for (int i = 0; i < num_threads; i++) thread_pool.emplace_back(&AsyncServer::HandleRpcs, this);
    for (auto& t : thread_pool) t.join();
}

void AsyncServer::HandleRpcs() {
    new CallData(&service_, cq_.get(), backend_);
    new StreamCallData(&service_, cq_.get());
    new ChatCallData(&service_, cq_.get());
    void* tag;
    bool ok;
    while (true) {
        if (!cq_->Next(&tag, &ok)) break;
        static_cast<CallDataInterface*>(tag)->Proceed(ok);
    }
}