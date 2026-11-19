import core.pipeline;
#include <cassert>
#include <iostream>
#include <string>

using namespace core::pipeline;

/// Test stage transforming int to string, explicitly deriving from IPipelineStage.
class IntToStringStage : public IPipelineStage<int, std::string> {
public:
    auto process(int value) -> std::optional<std::string> override {
        return std::to_string(value);
    }
};

/// Test stage transforming string to byte count, explicitly deriving from IPipelineStage.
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

    auto res = superPipe.process(12345);

    assert(res.has_value());
    assert(*res == 5);
    assert(capturedResult == 5);

    std::cout << "Pipeline module interface polymorphism test passed!" << std::endl;
    return 0;
}
