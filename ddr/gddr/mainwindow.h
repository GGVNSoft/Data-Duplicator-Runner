#pragma once

#include "device_scanner.h"
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    enum class Lang { Ru, En, Es };

    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onLanguageChanged(int index);
    void browseImage();
    void refreshDevices();
    void updateCommandPreview();
    void startWriteWorkflow();
    void handleProcessOutput();
    void handleProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    QString trText(const char* ru, const char* en, const char* es) const;
    void setupUi();
    void applyLanguage();
    void setUiLocked(bool locked);

    Lang lang_ = Lang::Ru;

    QLabel* langLabel_ = nullptr;
    QComboBox* langCombo_ = nullptr;

    QGroupBox* imgGroup_ = nullptr;
    QLineEdit* imageEdit_ = nullptr;
    QPushButton* browseBtn_ = nullptr;

    QGroupBox* devGroup_ = nullptr;
    QComboBox* deviceCombo_ = nullptr;
    QPushButton* refreshBtn_ = nullptr;

    QGroupBox* optGroup_ = nullptr;
    QLabel* bsLabel_ = nullptr;
    QComboBox* bsCombo_ = nullptr;
    QCheckBox* fsyncCheck_ = nullptr;
    QCheckBox* directIoCheck_ = nullptr;

    QGroupBox* cmdGroup_ = nullptr;
    QLineEdit* cmdPreviewEdit_ = nullptr;

    QProgressBar* progressBar_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPlainTextEdit* logOutput_ = nullptr;

    QPushButton* writeBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;

    QVector<BlockDevice> devices_;
    QProcess* ddProcess_ = nullptr;
    uint64_t imageSizeBytes_ = 0;
};
