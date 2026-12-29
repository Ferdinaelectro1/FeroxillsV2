//
// Created by ferdinand on 12/14/26.
//

#include <QTest>
#include <functional>
#include <memory>
#include "src/core/processing/ProcessingChain.h"

namespace {
SampleBlockPtr makeBlock(std::vector<double> samples) {
    auto b = std::make_shared<SampleBlock>();
    b->sampleRate = 1000.0;
    b->samples = std::move(samples);
    return b;
}

SampleBlockPtr mapSamples(const SampleBlockPtr &in, const std::function<double(double)> &f) {
    auto out = std::make_shared<SampleBlock>(*in);   // same metadata, own copy of the samples
    for (double &s : out->samples) s = f(s);
    return out;
}

/// A stage defined by a function, with counters so the tests can observe it.
class LambdaStage final : public IProcessingStage {
public:
    using Fn = std::function<SampleBlockPtr(SampleBlockPtr)>;
    explicit LambdaStage(Fn fn, int *calls = nullptr, int *resets = nullptr)
        : _fn(std::move(fn)), _calls(calls), _resets(resets) {}

    SampleBlockPtr process(SampleBlockPtr in) override {
        if (_calls) ++*_calls;
        return _fn(std::move(in));
    }
    void reset() override { if (_resets) ++*_resets; }

private:
    Fn _fn;
    int *_calls;
    int *_resets;
};
}

class ProcessingChainTest final : public QObject {
    Q_OBJECT
private slots:
    void anEmptyChainPassesTheSameBlockThrough() {
        ProcessingChain chain;
        const auto in = makeBlock({1, 2, 3});
        QVERIFY(chain.process(in) == in);   // same pointer: nothing was copied
    }

    void stagesRunInTheOrderTheyWereAppended() {
        const auto addOne  = [](SampleBlockPtr b) { return mapSamples(b, [](double s) { return s + 1; }); };
        const auto timesTwo = [](SampleBlockPtr b) { return mapSamples(b, [](double s) { return s * 2; }); };

        ProcessingChain addThenDouble;
        addThenDouble.append(std::make_unique<LambdaStage>(addOne));
        addThenDouble.append(std::make_unique<LambdaStage>(timesTwo));
        QVERIFY(addThenDouble.process(makeBlock({1, 2}))->samples == (std::vector<double>{4, 6}));   // (1+1)*2, (2+1)*2

        ProcessingChain doubleThenAdd;
        doubleThenAdd.append(std::make_unique<LambdaStage>(timesTwo));
        doubleThenAdd.append(std::make_unique<LambdaStage>(addOne));
        QVERIFY(doubleThenAdd.process(makeBlock({1, 2}))->samples == (std::vector<double>{3, 5}));   // 1*2+1, 2*2+1
    }

    void stopsAsSoonAsAStageHasNothingToPassOn() {
        int firstCalls = 0, secondCalls = 0;
        ProcessingChain chain;
        chain.append(std::make_unique<LambdaStage>([](SampleBlockPtr) { return SampleBlockPtr{}; }, &firstCalls));
        chain.append(std::make_unique<LambdaStage>([](SampleBlockPtr b) { return b; }, &secondCalls));

        QVERIFY(chain.process(makeBlock({1})) == nullptr);
        QCOMPARE(firstCalls, 1);
        QCOMPARE(secondCalls, 0);   // the next stage is never called with nothing
    }

    void aStageNeverModifiesItsInput() {
        ProcessingChain chain;
        chain.append(std::make_unique<LambdaStage>(
            [](SampleBlockPtr b) { return mapSamples(b, [](double s) { return -s; }); }));
        const auto in = makeBlock({1, 2, 3});

        const auto out = chain.process(in);

        QVERIFY(out != in);
        QVERIFY(in->samples == (std::vector<double>{1, 2, 3}));
        QVERIFY(out->samples == (std::vector<double>{-1, -2, -3}));
    }

    void aNullStageIsRefused() {
        ProcessingChain chain;
        QVERIFY(!chain.append(nullptr));
        QCOMPARE(chain.size(), size_t(0));
        QVERIFY(chain.process(makeBlock({1, 2, 3})) != nullptr);   // the chain still works
    }

    void resetReachesEveryStage() {
        int resetsA = 0, resetsB = 0;
        ProcessingChain chain;
        chain.append(std::make_unique<LambdaStage>([](SampleBlockPtr b) { return b; }, nullptr, &resetsA));
        chain.append(std::make_unique<LambdaStage>([](SampleBlockPtr b) { return b; }, nullptr, &resetsB));

        chain.reset();

        QCOMPARE(resetsA, 1);
        QCOMPARE(resetsB, 1);
    }
};

QTEST_MAIN(ProcessingChainTest)
#include "ProcessingChainTest.moc"