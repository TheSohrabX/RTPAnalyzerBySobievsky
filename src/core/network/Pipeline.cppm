module;

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

export module core.pipeline;

export namespace core::pipeline {

/// Abstract base interface representing any pipeline processing element.
template <typename InType, typename OutType>
class IPipelineStage {
public:
    /// Virtual destructor for interface compliance.
    virtual ~IPipelineStage() = default;

    /// Executes the stage transformation.
    virtual auto process(InType input) -> std::optional<OutType> = 0;
};

/// Interface for any stage or pipeline capable of emitting its output to a listener.
template <typename OutType>
class IObservableStage {
public:
    using OutputCallback = std::function<void(const OutType&)>;

    /// Virtual destructor for interface compliance.
    virtual ~IObservableStage() = default;

    /// Sets the output notification listener for ready items.
    virtual void setOutputListener(OutputCallback listener) = 0;
};

/// Concept requiring a stage to explicitly inherit from IPipelineStage<InType, OutType>.
template <typename StageType, typename InType, typename OutType>
concept StageConcept = std::derived_from<std::decay_t<StageType>, IPipelineStage<InType, OutType>>;

/// Concrete generic pipeline composed of recursive stages and nested pipelines.
template <typename InType, typename OutType>
class Pipeline : public IPipelineStage<InType, OutType>, public IObservableStage<OutType> {
public:
    using OutputCallback = typename IObservableStage<OutType>::OutputCallback;
    using StepFunction = std::function<std::optional<OutType>(InType)>;

    /// Constructs an empty pipeline.
    Pipeline() = default;

    /// Explicit constructor taking an initial step transformation.
    explicit Pipeline(StepFunction step) : m_executionStep{std::move(step)} {
    }

    /// Appends a stage derived from IPipelineStage or another Pipeline to this pipeline.
    template <typename NextOutType, typename NextStage>
        requires StageConcept<NextStage, OutType, NextOutType>
    auto then(std::shared_ptr<NextStage> nextStage) -> Pipeline<InType, NextOutType> {
        auto currentStep = this->m_executionStep;

        auto combinedStep = [currentStep, nextStage](InType input) -> std::optional<NextOutType> {
            auto intermediate = currentStep(std::move(input));

            if (!intermediate.has_value()) {
                return std::nullopt;
            }

            return nextStage->process(std::move(*intermediate));
        };

        return Pipeline<InType, NextOutType>(std::move(combinedStep));
    }

    /// Overload taking a concrete stage by value/move and wrapping into shared ownership.
    template <typename NextOutType, typename NextStage>
        requires StageConcept<NextStage, OutType, NextOutType>
    auto then(NextStage&& nextStage) -> Pipeline<InType, NextOutType> {
        return then<NextOutType>(std::make_shared<std::decay_t<NextStage>>(std::forward<NextStage>(nextStage)));
    }

    /// Processes an input through the entire pipeline chain.
    auto process(InType input) -> std::optional<OutType> override {
        if (!m_executionStep) {
            return std::nullopt;
        }

        auto result = m_executionStep(std::move(input));

        if (result.has_value() && m_outputListener) {
            m_outputListener(*result);
        }

        return result;
    }

    /// Attaches an output listener callback to observe produced items.
    void setOutputListener(OutputCallback listener) override {
        m_outputListener = std::move(listener);
    }

    /// Convenience invocation operator for streaming data into the pipe.
    auto operator()(InType input) -> std::optional<OutType> {
        return process(std::move(input));
    }

private:
    StepFunction m_executionStep{};
    OutputCallback m_outputListener{};
};

/// Factory function to initiate a pipeline from an IPipelineStage derived instance.
template <typename InType, typename OutType, typename Stage>
    requires StageConcept<Stage, InType, OutType>
auto makePipeline(std::shared_ptr<Stage> initialStage) -> Pipeline<InType, OutType> {
    auto step = [initialStage](InType input) -> std::optional<OutType> {
        return initialStage->process(std::move(input));
    };

    return Pipeline<InType, OutType>(std::move(step));
}

/// Factory overload taking an IPipelineStage rvalue or lvalue.
template <typename InType, typename OutType, typename Stage>
    requires StageConcept<Stage, InType, OutType>
auto makePipeline(Stage&& initialStage) -> Pipeline<InType, OutType> {
    return makePipeline<InType, OutType>(
        std::make_shared<std::decay_t<Stage>>(std::forward<Stage>(initialStage)));
}

} // namespace core::pipeline
