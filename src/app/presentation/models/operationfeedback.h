#pragma once

#include <QObject>
#include <QString>

namespace app::presentation::models
{
class OperationFeedback final : public QObject
{
    Q_OBJECT

signals:
    void verificationFinished(int operationId, bool success);
    void resultReported(int operationId, const QString& text, bool success);
    void progressFinished(int operationId);
    void operationCanceled(int operationId, const QString& reason);
};
} // namespace app::presentation::models
