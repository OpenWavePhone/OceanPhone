#pragma once

#include "Radio.h"

#include <QThread>

#include <memory>

class HalfRadioWorker;

class HalfRadio : public Radio
{
    Q_OBJECT

public:
    explicit HalfRadio(QObject *parent = nullptr);
    ~HalfRadio() override;

    void control(const QString &device, const QString &operation,
                 const QVariantMap &arguments = {}, const Done &done = {}) override;

private:
    QThread m_thread;
    std::unique_ptr<HalfRadioWorker> m_worker;
};
