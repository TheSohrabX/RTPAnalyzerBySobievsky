#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>

#include "Pipeline.h"

using namespace core::pipeline;

static constexpr int testInputValue    = 12'345;
static constexpr std::size_t expectedLen = 5;

/// Test stage transforming int to string.
class IntToStringStage : public IPipelineStage<int, std::string> {
public:
    auto process(int value) -> std::optional<std::string> override {
        return std::to_string(value);
    }
};

/// Test stage transforming string to byte count.
class StringLengthStage : public IPipelineStage<std::string, size_t> {
public:
    auto process(std::string text) -> std::optional<size_t> override {
        return text.length();
    }
};

/// Entry point verifying generic pipeline composition with polymorphic stages.
int main() {
    auto firstStage = makePipeline<int, std::string>(IntToStringStage{});
    auto superPipe = firstStage.then<size_t>(StringLengthStage{});

    size_t capturedResult = 0;
    superPipe.setOutputListener([&capturedResult](const size_t& len) {
        capturedResult = len;
    });

    auto res = superPipe.process(testInputValue);

    assert(res.has_value());
    assert(*res == expectedLen);
    assert(capturedResult == expectedLen);

    std::cout << "Pipeline module interface polymorphism test passed!" << std::endl;
    return 0;
}
