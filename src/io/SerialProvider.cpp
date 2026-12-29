//
// Created by ferdinand on 8/17/26.
//


#include "SerialProvider.h"

#include <iostream>
#include <QDebug>

#include "SerialPortUtils.h"

SerialSettings::SerialSettings() {
    _portName = SerialPortUtils::getDefaultPortName();
}

SerialProvider::SerialProvider(QObject *parent) : ISampleProvider(parent) {
    _serialPort = new QSerialPort(this);
    _serialPort->setDataBits(QSerialPort::Data8);
    _serialPort->setParity(QSerialPort::NoParity);
    _serialPort->setStopBits(QSerialPort::OneStop);
    _serialPort->setFlowControl(QSerialPort::NoFlowControl);
    connect_acquisitionSignal();
    _samples.reserve(512);
    _settings = nullptr;
}

SerialProvider::~SerialProvider() {
    _serialPort->close();
}

void SerialProvider::doStartAcquisition(const ProviderSettings* settings) {
    auto new_settings =  dynamic_cast<const SerialSettings *>(settings);
    if (!new_settings) {
        qWarning() << Q_FUNC_INFO << "this ProviderSettings in parameter is not SerialSettings";
        return;
    }
    _settings =  std::unique_ptr<const SerialSettings>(dynamic_cast<const SerialSettings *>(settings->clone()));
    _serialPort->setPortName(_settings->getPortName());
    _serialPort->setBaudRate(_settings->getBaudRate());
    _serialPort->open(QSerialPort::ReadOnly);
}

void SerialProvider::doStopAcquisition() {
    _serialPort->close();
    emit providerStopped(ProviderState::SUCCESS);
}

void SerialProvider::doModifyAcquisitionSettings(const ProviderSettings *settings) {
    auto new_settings =  dynamic_cast<const SerialSettings *>(settings);
    if (!new_settings) {
        qWarning() << Q_FUNC_INFO << "this ProviderSettings in parameter is not SerialSettings";
        return;
    }
    QString  oldPortName = "";
    if (_settings) {
        oldPortName = _settings->getPortName();
    }
    _settings =  std::unique_ptr<const SerialSettings>(dynamic_cast<const SerialSettings *>(settings->clone()));
    if (oldPortName != _settings->getPortName()) {
        _serialPort->close();
        _serialPort->setPortName(_settings->getPortName());
        _serialPort->open(QSerialPort::ReadOnly);
    }
    _serialPort->setBaudRate(_settings->getBaudRate());
}

void SerialProvider::connect_acquisitionSignal() {
    if (!_serialPort) return;
    // Current protocol: one byte = one 8-bit sample, with NO framing and NO channel number.
    // A lost or extra byte cannot be detected, and only one channel can be carried.
    // The sample rate is provisional: 8N1 puts 10 bits on the wire per byte, so the upper
    // bound is baudRate / 10 samples per second (the real rate is set by the firmware).
    connect(_serialPort,&QSerialPort::readyRead,this,[this]() {
        if (!_settings) {
            qWarning() << "The settings null";
            return;
        }
       const QByteArray data = _serialPort->readAll();
        for (const char c : data) {
            const auto sample = static_cast<uint8_t>(c);
            const double sample_voltage = static_cast<double>(sample) * _settings->getMaxVoltage() / _settings->getResolution();
            _samples.push_back(sample_voltage);
            if (_samples.size() >= N_samples_per_packet) {
                auto block = std::make_shared<SampleBlock>();
                block->channel    = 0;
                // 8N1 framing = 10 bits on the wire per byte (start + 8 data + stop)
                block->sampleRate = static_cast<double>(_settings->getBaudRate()) / 10.0;
                block->startIndex = _nextIndex;
                block->samples    = std::move(_samples);   // steal the data, no copy
                _nextIndex       += block->samples.size();
                _samples.clear();                          // moved-from: put it back in a known state
                emit samplesAvailable(block);
            }
        }
    });
}
