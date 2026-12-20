//
// Created by ferdinand on 8/1/26.
//

#include "SoftwareProvider.h"
#include <QRandomGenerator>

SoftwareProvider::SoftwareProvider(QObject *parent)
    : ISampleProvider(parent)
{
    m_timer = new QTimer(this);
    m_settings = nullptr;
    connect(m_timer,&QTimer::timeout,this,&SoftwareProvider::send_Samples);
}

void SoftwareProvider::doStartAcquisition(const ProviderSettings *settings)
{
    const auto *softSettings = dynamic_cast<const SoftwareProviderSettings *>(settings);
    if (!softSettings) {
        qWarning() << Q_FUNC_INFO << "this ProviderSettings in parameter is not SoftWareSettings";
        return;
    }
    m_settings =  std::unique_ptr<const SoftwareProviderSettings>(dynamic_cast<const SoftwareProviderSettings *>(softSettings->clone()));
    m_timer->setInterval(softSettings->get_interval_ms());
    m_clock.start();
    m_indexAtStart = m_nextIndex;   // indices keep counting across a stop/start
    m_timer->start();
}

void SoftwareProvider::doStopAcquisition()
{
    m_timer->stop();
    emit providerStopped(ProviderState::SUCCESS);
}

void SoftwareProvider::doModifyAcquisitionSettings(const ProviderSettings *settings)
{   const auto *softSettings = dynamic_cast<const SoftwareProviderSettings *>(settings);
    if (!softSettings) {
        qWarning() << Q_FUNC_INFO << "this ProviderSettings in parameter is not SoftWareSettings";
        return;
    }
    m_settings = std::unique_ptr<const SoftwareProviderSettings>(dynamic_cast<const SoftwareProviderSettings *>(softSettings->clone()));
    m_timer->stop();
    m_timer->setInterval(softSettings->get_interval_ms());
    m_timer->start();
}

void SoftwareProvider::send_Samples()
{
    // Real time: how many samples should exist by now, minus those already produced.
    const double elapsedSeconds = static_cast<double>(m_clock.nsecsElapsed()) * 1e-9;
    const uint64_t target = m_indexAtStart + static_cast<uint64_t>(elapsedSeconds * kSampleRate);
    if (target <= m_nextIndex) return;               // nothing is due yet
    const uint64_t count = target - m_nextIndex;

    auto block = std::make_shared<SampleBlock>();
    block->channel    = 0;
    block->sampleRate = kSampleRate;
    block->startIndex = m_nextIndex;
    block->samples.reserve(count);

    constexpr double dt = 1.0 / kSampleRate;

    for (uint64_t i = 0; i < count; ++i) {
        const double t = m_nextIndex * dt;

        double value = 0.0;
        switch (m_settings->get_type()) {
            case SignalType::SINUS:
                value =
                    m_settings->get_voltage() *
                        std::sin(2.0 * M_PI *
                             m_settings->get_frequency() * t +
                         m_settings->get_phase());
                break;
            case SignalType::AM:
                value = m_settings->get_voltage() *
                        std::sin(2.0 * M_PI *
                             m_settings->get_frequency() * t +
                         m_settings->get_phase()) ;
                value =  value *
                        std::sin(2.0 * M_PI *
                             m_settings->get_frequency()*30 * t +
                         m_settings->get_phase()) ;
                break;
            case SignalType::FM:
                value = m_settings->get_voltage() *
                        std::sin(2.0 * M_PI *
                             m_settings->get_frequency() * t +
                         m_settings->get_phase());
                value =  m_settings->get_voltage() *
                        std::sin(2.0 * M_PI *
                             value * t +
                         m_settings->get_phase()) ;
                break;
            case SignalType::CONTINU:
                value = m_settings->get_voltage();
                break;
            case SignalType::CARRE:
                value = (std::sin(2.0 * M_PI *
                         m_settings->get_frequency() * t +
                         m_settings->get_phase())  >= 0) ? m_settings->get_voltage() : -  m_settings->get_voltage();
                break;
            case SignalType::PWM:
            {
                const double phase = std::fmod(
                    m_settings->get_frequency() * t +
                    m_settings->get_phase() / (2.0 * M_PI),
                    1.0
                );

                value = (phase < m_settings->get_duty())
                        ? m_settings->get_voltage()
                        : -m_settings->get_voltage();
            }
                break;
            case SignalType::TRIANGLE :
                value = 2 * m_settings->get_voltage() / M_PI* std::asin(sin(2.0 * M_PI *
                         m_settings->get_frequency() * t +
                         m_settings->get_phase()));
                break;
            case SignalType::RAMPE:
                value = 2*m_settings->get_voltage() * (
                    (t/(1.0/m_settings->get_frequency())) - floor(t/(1.0/m_settings->get_frequency()) + 0.5)
                    );
                break;
            case SignalType::RANDOM: {
                constexpr double N = 1.0;
                value = m_settings->get_voltage()* (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * N;
                break;
            }
            case SignalType::RISING_PULSE:
                if (t >= m_settings->get_rising_time() && t < m_settings->get_rising_time() + 7*dt) {
                    value = m_settings->get_voltage();
                }
                else {
                    value = 0.0;
                }
                break;
            case SignalType::ZERO :
                value = 0.0;
                break;
            default:
                break;
        }

        block->samples.push_back(value);
        ++m_nextIndex;
    }
    emit samplesAvailable(block);   // shared_ptr<SampleBlock> converts to shared_ptr<const SampleBlock>s
}

