#include <iostream>
#include <memory>
#include <chrono>
#include <string>

#include <grpcpp/grpcpp.h>
#include "rpc.grpc.pb.h"

using namespace std;
using grpc::Channel;
using grpc::ClientContext;
using grpc::Status;
using async_rpc::RPCService;
using async_rpc::sendMessage;
using async_rpc::replyMessage;
using async_rpc::streamReply;
using async_rpc::streamRequest;
using async_rpc::chatMessage;

class Client {
private:
    unique_ptr<RPCService::Stub> stub_;
public:
    Client(shared_ptr<Channel> channel){
        stub_ = RPCService::NewStub(channel);
    }
    bool SendMess(string& message){
        sendMessage newMessage;
        newMessage.set_message(message);
        replyMessage reply;
        ClientContext context;
        auto deadline = chrono::system_clock::now() + chrono::milliseconds(500);
        context.set_deadline(deadline);
        Status status = stub_->SendMessage(&context, newMessage, &reply);
        if (status.ok()){
            cout << "Received Reply: " << (reply.received()? "YES" : "NO") << endl;
            if (reply.received()) cout << "Received Message: " << reply.message() << endl;
            return reply.received();
        }else{
            if (status.error_code() == grpc::StatusCode::DEADLINE_EXCEEDED) {
                std::cout << "RPC Timed Out! Server is too slow." << std::endl;
            } else {
                std::cout << "RPC Failed: " << status.error_message() << std::endl;
            }
            return false;
        }
    }
    void requestNumbers(int start){
        streamRequest request;
        request.set_start(start);
        ClientContext context;
        unique_ptr<grpc::ClientReader<streamReply>> reader(stub_->StreamNumbers(&context, request));
        streamReply reply;
        while(reader->Read(&reply)){
            cout << "Stream Received: " << reply.current_number() << endl;
        }
        Status status = reader->Finish();
        if (status.ok()){
            cout << "Stream Finished Successfully!" << endl;
        }else{
            cout << "Stream Failed!" << endl;
        }
    }
    void startChat(){
        ClientContext context;
        context.AddMetadata("custom-auth-token", "raft-123");
        shared_ptr<grpc::ClientReaderWriter<chatMessage, chatMessage>> stream(stub_->ChatService(&context));
        for (int i = 0; i < 5; i++){
            chatMessage msg;
            msg.set_text("Ping " + std::to_string(i));
            stream->Write(msg);
            std::cout << "Sent: " << msg.text() << std::endl;
            chatMessage server_reply;
            stream->Read(&server_reply);
            std::cout << "Received: " << server_reply.text() << std::endl;
        }
        stream->WritesDone();
        Status status = stream->Finish();
        if (status.ok()){
            cout << "Chat Finished." << endl;
        }else{
            cout << "Chat Failed!" << endl;
        }
    }
};

int main(){
    string target_str = "localhost:50051";
   Client client(grpc::CreateChannel(target_str, grpc::InsecureChannelCredentials()));
    cout << "Sending Message to server..." << endl;
    client.startChat();
    string message = "Hello this is client...";
    client.SendMess(message);
    client.requestNumbers(27);
}