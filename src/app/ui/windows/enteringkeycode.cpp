#include "app/ui/windows/enteringkeycode.h"
#include "app/ui/windows/mainwindow.h"

#include <QApplication>
#include <QClipboard>
#include <QMetaObject>
#include <QTimer>

#include "ui_enteringkeycode.h"

namespace app::ui
{
EnteringKeyCode::EnteringKeyCode(app::core::Activate& activate, QWidget *parent) :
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
    ui->keyEdit->setPlaceholderText(tr("Поле для ключа продукта"));
    ui->keyEdit->setToolTip(
        tr("Если в буфере обмена есть корректный ключ, окно подставит и применит его автоматически."));

    ui->hwidEdit->setToolTip(tr("ID машины"));

    connect(ui->hwidEdit, &QLineEdit::cursorPositionChanged, [this]() {
        ui->hwidEdit->selectAll();
    });

    connect(ui->registerButton, &QPushButton::clicked, this, &EnteringKeyCode::applyEnteredKey);
    if (auto* clipboard = QApplication::clipboard())
    {
        connect(clipboard, &QClipboard::dataChanged, this, &EnteringKeyCode::handleClipboardChanged);
        connect(clipboard, &QClipboard::selectionChanged, this, &EnteringKeyCode::handleClipboardChanged);
    }
    if (auto* mw = qobject_cast<MainWindow*>(parent))
    {
        connect(this, &EnteringKeyCode::activationStateChanged, mw, [mw]() {
            QMetaObject::invokeMethod(mw, "applyRegisteredUiState");
        });
    }

    ui->hwidEdit->setText(QString(activate_.GetHWID().toHex()));
    QTimer::singleShot(0, this, &EnteringKeyCode::handleClipboardChanged);
}

EnteringKeyCode::~EnteringKeyCode()
{
    delete ui;
}

void EnteringKeyCode::applyEnteredKey()
{
    tryApplyKey(ui->keyEdit->toPlainText(), true);
}

void EnteringKeyCode::handleClipboardChanged()
{
    tryApplyClipboardKey();
}

bool EnteringKeyCode::tryApplyKey(const QString& keyText, bool showErrors)
{
    if (!activate_.ActivateKey(keyText))
    {
        if (showErrors)
        {
            QMessageBox::warning(
                this,
                tr("Активация продукта"),
                tr("Некорректный ключ продукта.\nПожалуйста, свяжитесь с нами по электронной почте pio@ite.spb.ru, для анализа проблемы."),
                QMessageBox::Ok);
        }
        return false;
    }

    emit activationStateChanged();
    close();
    return true;
}

void EnteringKeyCode::tryApplyClipboardKey()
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

