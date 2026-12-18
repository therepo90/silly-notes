#include "core/ResourceMonitor.h"

#include "testing/FakeResourceSampler.h"

#include <QSignalSpy>
#include <QTest>

using namespace std::chrono_literals;

class ResourceMonitorTest final : public QObject {
    Q_OBJECT

private:
    static std::unique_ptr<ResourceMonitor> monitorWith(const std::shared_ptr<FakeResourceSampler::State>& state,
                                                        ResourceMonitor::Intervals intervals) {
        return std::make_unique<ResourceMonitor>(std::make_unique<FakeResourceSampler>(state), intervals);
    }

private slots:
    void samplesOnStart() {
        auto state = std::make_shared<FakeResourceSampler::State>();
        state->next.threads = 7;
        auto monitor = monitorWith(state, {10ms, 60s});
        QSignalSpy sampled(monitor.get(), &ResourceMonitor::sampled);

        monitor->start();

        QCOMPARE(sampled.count(), 1);
        QCOMPARE(monitor->last().threads, 7);
    }

    void samplesOftenOnlyWhileShown() {
        auto state = std::make_shared<FakeResourceSampler::State>();
        auto monitor = monitorWith(state, {10ms, 60s});
        monitor->start();
        QTest::qWait(60);
        const int idleCalls = state->calls;

        monitor->setLive(true);
        QTRY_VERIFY(state->calls >= idleCalls + 3);
        monitor->setLive(false);
        const int afterHide = state->calls;
        QTest::qWait(60);

        QCOMPARE(idleCalls, 1);
        QCOMPARE(state->calls, afterHide);
        QVERIFY(!monitor->isLive());
    }

    void staysLiveWhileAnyWindowShowsIt() {
        auto state = std::make_shared<FakeResourceSampler::State>();
        auto monitor = monitorWith(state, {10ms, 60s});
        monitor->start();

        monitor->setLive(true);
        monitor->setLive(true);
        monitor->setLive(false);

        QVERIFY(monitor->isLive());
    }

    void describesSampleForTheLog() {
        ResourceSample sample;
        sample.workingSetBytes = 50 * 1024 * 1024;
        sample.threads = 12;
        sample.handles = 300;
        sample.cpuPercent = 2.5;
        sample.uptime = 90s;

        const QString text = ResourceMonitor::describe(sample);

        QVERIFY(text.contains(QStringLiteral("working set 50.0 MB")));
        QVERIFY(text.contains(QStringLiteral("CPU 2.5%")));
        QVERIFY(text.contains(QStringLiteral("threads 12")));
        QVERIFY(text.contains(QStringLiteral("handles 300")));
        QVERIFY(text.contains(QStringLiteral("uptime 90 s")));
    }
};

QTEST_GUILESS_MAIN(ResourceMonitorTest)
#include "ResourceMonitor.test.moc"
