#pragma once
#include <string>
using namespace std;

class StateMachine {
public:
    virtual ~StateMachine() = default;
    virtual string ProcessMessage(const string& input_msg) = 0;
    virtual int GetNextNumber(int start, int current_number) = 0;
};