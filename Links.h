#pragma once

#include <OpenWave/ApplicationsClient.h>
#include <QObject>

// Opens an address, such as that of a contact, in the application for it.
class Links : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE void open(const QString &uri)
    {
        m_applications.openUri(uri, [this](const QVariantList &answer, const QString &error) {
            if (!error.isEmpty() || answer.value(0).toString().isEmpty())
                emit failed();
        });
    }

signals:
    void failed();

private:
    ApplicationsClient m_applications;
};
