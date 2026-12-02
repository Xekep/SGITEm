#include "app/ui/windows/enteringkeycode.h"
#include "app/ui/windows/mainwindow.h"

#include <QApplication>
#include <QClipboard>
#include <QMetaObject>
#include <QTimer>

#include "ui_enteringkeycode.h"
#include "app/core/utf8text.h"

namespace app::ui
{
namespace
{
QString invalidActivationKeyMessage()
{
    return app::core::utf8::u8s(
        u8"Некорректный ключ продукта.\nПожалуйста, свяжитесь с нами по электронной почте pio@ite.spb.ru, для анализа проблемы.");
}
} // namespace

ActivationKeyDialog::ActivationKeyDialog(app::core::Activate& activate, QWidget *parent) :
    QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::CustomizeWindowHint | Qt::WindowCloseButtonHint),
    ui(new Ui::EnteringKeyCode),
    activate_(activate)
{
    ui->setupUi(this);
    setFixedSize(size());
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);

    QFont font;
    font.setFamily("Courier");
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    font.setPixelSize(ui->keyEdit->width()/65*5/3);

    ui->keyEdit->setFont(font);
    ui->keyEdit->setPlaceholderText(app::core::utf8::u8s(u8"Поле для ключа продукта"));
    ui->keyEdit->setToolTip(
        app::core::utf8::u8s(u8"Если в буфере обмена есть корректный ключ, окно подставит и применит его автоматически."));

    ui->hwidEdit->setToolTip(app::core::utf8::u8s(u8"ID машины"));

    connect(ui->hwidEdit, &QLineEdit::cursorPositionChanged, [this]() {
        ui->hwidEdit->selectAll();
    });

    connect(ui->registerButton, &QPushButton::clicked, this, &ActivationKeyDialog::applyEnteredKey);
    if (auto* clipboard = QApplication::clipboard())
    {
        connect(clipboard, &QClipboard::dataChanged, this, &ActivationKeyDialog::handleClipboardChanged);
        connect(clipboard, &QClipboard::selectionChanged, this, &ActivationKeyDialog::handleClipboardChanged);
    }
    if (auto* mw = qobject_cast<MainWindow*>(parent))
    {
        connect(this, &ActivationKeyDialog::activationStateChanged, mw, [mw]() {
            QMetaObject::invokeMethod(mw, "applyRegisteredUiState");
        });
    }

    ui->hwidEdit->setText(QString(activate_.GetHWID().toHex()));
    QTimer::singleShot(0, this, &ActivationKeyDialog::handleClipboardChanged);
}

ActivationKeyDialog::~ActivationKeyDialog()
{
    delete ui;
}

void ActivationKeyDialog::applyEnteredKey()
{
    tryApplyKey(ui->keyEdit->toPlainText(), true);
}

void ActivationKeyDialog::handleClipboardChanged()
{
    tryApplyClipboardKey();
}

bool ActivationKeyDialog::tryApplyKey(const QString& keyText, bool showErrors)
{
    using ActivationError = app::core::Activate::ActivationError;
    ActivationError error = ActivationError::None;
    if (!activate_.ActivateKey(keyText, &error))
    {
        const bool storageFailed = error == ActivationError::StorageError;
        if (showErrors || storageFailed)
        {
            QMessageBox::warning(
                this,
                app::core::utf8::u8s(u8"Активация продукта"),
                storageFailed ? app::core::utf8::u8s(u8"Не удалось сохранить ключ активации. Проверьте доступ к папке настроек и повторите попытку.")
                              : invalidActivationKeyMessage(),
                QMessageBox::Ok);
        }
        return false;
    }

    emit activationStateChanged();
    close();
    return true;
}

void ActivationKeyDialog::tryApplyClipboardKey()
{
    if (clipboardAutoApplyInProgress_)
        return;

    auto* clipboard = QApplication::clipboard();
    if (clipboard == nullptr)
        return;

    const auto tryCandidate = [this](const QString& rawText) {
        QString candidate = rawText.trimmed();
        if (candidate.startsWith(QChar(0xFEFF)))
            candidate.remove(0, 1);
        if (candidate.isEmpty() || candidate == lastAutoAppliedKey_)
            return false;
        if (!activate_.CanActivateKey(candidate))
            return false;

        lastAutoAppliedKey_ = candidate;
        clipboardAutoApplyInProgress_ = true;
        ui->keyEdit->setPlainText(candidate);
        const bool applied = tryApplyKey(candidate, false);
        clipboardAutoApplyInProgress_ = false;
        return applied;
    };

    if (tryCandidate(clipboard->text(QClipboard::Clipboard)))
        return;

    tryCandidate(clipboard->text(QClipboard::Selection));
}
} // namespace app::ui
