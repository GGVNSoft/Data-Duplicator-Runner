#include "mainwindow.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <unistd.h>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setupUi();
    applyLanguage();
    refreshDevices();
    updateCommandPreview();
}

MainWindow::~MainWindow() {
    if (ddProcess_ && ddProcess_->state() != QProcess::NotRunning) {
        ddProcess_->kill();
        ddProcess_->waitForFinished(2000);
    }
}

QString MainWindow::trText(const char* ru, const char* en, const char* es) const {
    switch (lang_) {
    case Lang::En: return QString::fromUtf8(en);
    case Lang::Es: return QString::fromUtf8(es);
    case Lang::Ru:
    default:       return QString::fromUtf8(ru);
    }
}

void MainWindow::setupUi() {
    resize(640, 560);

    auto* central = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setSpacing(12);
    mainLayout->setContentsMargins(16, 16, 16, 16);

    // Выбор языка
    auto* langLayout = new QHBoxLayout();
    langLabel_ = new QLabel(this);
    langCombo_ = new QComboBox(this);
    langCombo_->addItem("Русский (ru)", static_cast<int>(Lang::Ru));
    langCombo_->addItem("English (en)", static_cast<int>(Lang::En));
    langCombo_->addItem("Español (es)", static_cast<int>(Lang::Es));
    langCombo_->setFixedWidth(160);
    langLayout->addStretch();
    langLayout->addWidget(langLabel_);
    langLayout->addWidget(langCombo_);
    mainLayout->addLayout(langLayout);

    // 1. Выбор образа
    imgGroup_ = new QGroupBox(this);
    auto* imgLayout = new QHBoxLayout(imgGroup_);
    imageEdit_ = new QLineEdit(this);
    browseBtn_ = new QPushButton(this);
    imgLayout->addWidget(imageEdit_);
    imgLayout->addWidget(browseBtn_);
    mainLayout->addWidget(imgGroup_);

    // 2. Выбор накопителя
    devGroup_ = new QGroupBox(this);
    auto* devLayout = new QHBoxLayout(devGroup_);
    deviceCombo_ = new QComboBox(this);
    refreshBtn_ = new QPushButton(this);
    refreshBtn_->setFixedWidth(110);
    devLayout->addWidget(deviceCombo_, 1);
    devLayout->addWidget(refreshBtn_);
    mainLayout->addWidget(devGroup_);

    // 3. Параметры записи
    optGroup_ = new QGroupBox(this);
    auto* optLayout = new QHBoxLayout(optGroup_);
    bsLabel_ = new QLabel(this);
    optLayout->addWidget(bsLabel_);

    bsCombo_ = new QComboBox(this);
    bsCombo_->addItems({"1M", "4M", "8M", "16M", "512K"});
    bsCombo_->setCurrentText("4M");
    optLayout->addWidget(bsCombo_);

    fsyncCheck_ = new QCheckBox("conv=fsync", this);
    fsyncCheck_->setChecked(true);
    optLayout->addWidget(fsyncCheck_);

    directIoCheck_ = new QCheckBox("oflag=direct", this);
    directIoCheck_->setChecked(false);
    optLayout->addWidget(directIoCheck_);
    optLayout->addStretch();
    mainLayout->addWidget(optGroup_);

    // 4. Предпросмотр команды
    cmdGroup_ = new QGroupBox(this);
    auto* cmdLayout = new QVBoxLayout(cmdGroup_);
    cmdPreviewEdit_ = new QLineEdit(this);
    cmdPreviewEdit_->setReadOnly(true);
    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::TypeWriter);
    cmdPreviewEdit_->setFont(monoFont);
    cmdLayout->addWidget(cmdPreviewEdit_);
    mainLayout->addWidget(cmdGroup_);

    // 5. Прогресс и лог
    statusLabel_ = new QLabel(this);
    progressBar_ = new QProgressBar(this);
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);

    logOutput_ = new QPlainTextEdit(this);
    logOutput_->setReadOnly(true);
    logOutput_->setFont(monoFont);
    logOutput_->setMaximumHeight(120);

    mainLayout->addWidget(statusLabel_);
    mainLayout->addWidget(progressBar_);
    mainLayout->addWidget(logOutput_);

    // 6. Кнопки управления
    auto* btnLayout = new QHBoxLayout();
    cancelBtn_ = new QPushButton(this);
    cancelBtn_->setEnabled(false);

    writeBtn_ = new QPushButton(this);
    writeBtn_->setMinimumHeight(38);
    writeBtn_->setStyleSheet(
        "QPushButton { background-color: #c62828; color: white; font-weight: bold; border-radius: 4px; }"
        "QPushButton:hover { background-color: #b71c1c; }"
        "QPushButton:disabled { background-color: #777777; color: #cccccc; }"
        );

    btnLayout->addStretch();
    btnLayout->addWidget(cancelBtn_);
    btnLayout->addWidget(writeBtn_);
    mainLayout->addLayout(btnLayout);

    setCentralWidget(central);

    connect(langCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onLanguageChanged);
    connect(browseBtn_, &QPushButton::clicked, this, &MainWindow::browseImage);
    connect(refreshBtn_, &QPushButton::clicked, this, &MainWindow::refreshDevices);
    connect(imageEdit_, &QLineEdit::textChanged, this, &MainWindow::updateCommandPreview);
    connect(deviceCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::updateCommandPreview);
    connect(bsCombo_, &QComboBox::currentTextChanged, this, &MainWindow::updateCommandPreview);
    connect(fsyncCheck_, &QCheckBox::toggled, this, &MainWindow::updateCommandPreview);
    connect(directIoCheck_, &QCheckBox::toggled, this, &MainWindow::updateCommandPreview);
    connect(writeBtn_, &QPushButton::clicked, this, &MainWindow::startWriteWorkflow);
    connect(cancelBtn_, &QPushButton::clicked, this, [this]() {
        if (ddProcess_ && ddProcess_->state() != QProcess::NotRunning) {
            ddProcess_->kill();
            logOutput_->appendPlainText(trText(
                "[!] Запись прервана пользователем.",
                "[!] Write cancelled by user.",
                "[!] Escritura cancelada por el usuario."
                ));
        }
    });
}

void MainWindow::applyLanguage() {
    setWindowTitle(trText(
        "GDDR — Graphical Data Duplicator Runner",
        "GDDR — Graphical Data Duplicator Runner",
        "GDDR — Graphical Data Duplicator Runner"
        ));

    langLabel_->setText(trText("Язык:", "Language:", "Idioma:"));
    imgGroup_->setTitle(trText("1. Образ диска (.iso / .img)", "1. Disk image (.iso / .img)", "1. Imagen de disco (.iso / .img)"));
    imageEdit_->setPlaceholderText(trText("Выберите файл образа...", "Select an image file...", "Selecciona un archivo de imagen..."));
    browseBtn_->setText(trText("Обзор...", "Browse...", "Examinar..."));

    devGroup_->setTitle(trText("2. Целевое устройство", "2. Target device", "2. Dispositivo de destino"));
    refreshBtn_->setText(trText("Обновить", "Refresh", "Actualizar"));

    optGroup_->setTitle(trText("3. Параметры dd", "3. dd options", "3. Opciones de dd"));
    bsLabel_->setText(trText("Размер блока (bs):", "Block size (bs):", "Tamaño de bloque (bs):"));

    cmdGroup_->setTitle(trText("Сформированная команда", "Generated command", "Comando generado"));
    logOutput_->setPlaceholderText(trText("Здесь появится лог выполнения...", "Execution log will appear here...", "Aquí aparecerá el registro..."));

    if (!ddProcess_ || ddProcess_->state() == QProcess::NotRunning) {
        statusLabel_->setText(trText("Готов к работе.", "Ready.", "Listo."));
    }

    cancelBtn_->setText(trText("Остановить", "Stop", "Detener"));
    writeBtn_->setText(trText("Записать образ", "Write image", "Escribir imagen"));
}

void MainWindow::onLanguageChanged(int index) {
    int data = langCombo_->itemData(index).toInt();
    lang_ = static_cast<Lang>(data);
    applyLanguage();
    refreshDevices();
    updateCommandPreview();
}

void MainWindow::browseImage() {
    QString file = QFileDialog::getOpenFileName(
        this,
        trText("Выберите образ для записи", "Select image to write", "Selecciona la imagen a escribir"),
        QDir::homePath(),
        trText(
            "Образы дисков (*.iso *.img *.raw *.bin);;Все файлы (*)",
            "Disk images (*.iso *.img *.raw *.bin);;All files (*)",
            "Imágenes de disco (*.iso *.img *.raw *.bin);;Todos los archivos (*)"
            )
        );
    if (!file.isEmpty()) {
        imageEdit_->setText(file);
    }
}

void MainWindow::refreshDevices() {
    deviceCombo_->clear();
    devices_ = DeviceScanner::scan();

    if (devices_.isEmpty()) {
        deviceCombo_->addItem(trText("Накопители не найдены", "No devices found", "No se encontraron dispositivos"));
        writeBtn_->setEnabled(false);
        return;
    }

    for (const auto& dev : devices_) {
        QString label = QString("%1 — %2 (%3)").arg(dev.path, dev.model, dev.formattedSize());
        if (dev.is_system) {
            label += trText(" [СИСТЕМНЫЙ - ЗАБЛОКИРОВАНО]", " [SYSTEM - LOCKED]", " [SISTEMA - BLOQUEADO]");
        } else if (dev.removable) {
            label += " [USB]";
        }
        deviceCombo_->addItem(label);
    }
    updateCommandPreview();
}

void MainWindow::updateCommandPreview() {
    QString imgPath = imageEdit_->text().trimmed();
    int idx = deviceCombo_->currentIndex();

    if (idx < 0 || idx >= devices_.size()) {
        cmdPreviewEdit_->setText(trText("Выберите устройство...", "Select a device...", "Selecciona un dispositivo..."));
        writeBtn_->setEnabled(false);
        return;
    }

    const BlockDevice& target = devices_[idx];
    QString placeholder = trText("<образ.iso>", "<image.iso>", "<imagen.iso>");
    QString ifArg = imgPath.isEmpty() ? placeholder : QString("\"%1\"").arg(imgPath);
    QString cmd = QString("dd if=%1 of=%2 bs=%3 status=progress")
                      .arg(ifArg, target.path, bsCombo_->currentText());

    if (fsyncCheck_->isChecked()) cmd += " conv=fsync";
    if (directIoCheck_->isChecked()) cmd += " oflag=direct";

    cmdPreviewEdit_->setText(cmd);
    writeBtn_->setEnabled(!target.is_system);
}

void MainWindow::startWriteWorkflow() {
    QString imgPath = imageEdit_->text().trimmed();
    QFileInfo imgInfo(imgPath);

    if (imgPath.isEmpty() || !imgInfo.exists() || !imgInfo.isFile()) {
        QMessageBox::warning(
            this,
            trText("Ошибка", "Error", "Error"),
            trText("Укажите существующий файл образа!", "Specify an existing image file!", "¡Especifica un archivo de imagen existente!")
            );
        return;
    }

    int idx = deviceCombo_->currentIndex();
    if (idx < 0 || idx >= devices_.size()) return;
    const BlockDevice& target = devices_[idx];

    if (target.is_system) {
        QMessageBox::critical(
            this,
            trText("Блокировка", "Blocked", "Bloqueado"),
            trText("Запись на системный диск запрещена!", "Writing to a system drive is forbidden!", "¡Está prohibido escribir en el disco del sistema!")
            );
        return;
    }

    imageSizeBytes_ = static_cast<uint64_t>(imgInfo.size());
    if (imageSizeBytes_ > target.size_bytes) {
        QMessageBox::critical(
            this,
            trText("Ошибка", "Error", "Error"),
            trText("Размер образа больше объёма накопителя!", "Image size exceeds device capacity!", "¡El tamaño de la imagen supera la capacidad del dispositivo!")
            );
        return;
    }

    auto reply = QMessageBox::warning(
        this,
        trText("Внимание! Уничтожение данных", "Warning! Data destruction", "¡Atención! Destrucción de datos"),
        trText(
            "Все данные на %1 (%2 — %3) скажут «пока-пока» и будут уничтожены!\n\nПродолжить?",
            "All data on %1 (%2 — %3) will say bye-bye and be wiped!\n\nContinue?",
            "¡Todos los datos en %1 (%2 — %3) dirán adiós y se borrarán!\n\n¿Continuar?"
            ).arg(target.path, target.model, target.formattedSize()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
        );

    if (reply != QMessageBox::Yes) return;

    bool ok = false;
    QString typedName = QInputDialog::getText(
        this,
        trText("Повторное подтверждение", "Second confirmation", "Segunda confirmación"),
        trText(
            "Введите имя устройства (%1) для подтверждения:",
            "Type the device name (%1) to confirm:",
            "Escribe el nombre del dispositivo (%1) para confirmar:"
            ).arg(target.name),
        QLineEdit::Normal,
        "",
        &ok
        );

    if (!ok || typedName.trimmed() != target.name) {
        QMessageBox::information(
            this,
            trText("Отмена", "Cancelled", "Cancelado"),
            trText("Имя не совпало. Запись отменена.", "Name mismatch. Write cancelled.", "El nombre no coincide. Escritura cancelada.")
            );
        return;
    }

    QStringList scriptSteps;
    for (const QString& part : DeviceScanner::getMountedPartitions(target.name)) {
        scriptSteps << QString("umount '%1' 2>/dev/null || true").arg(part);
    }

    QString safeImgPath = imgPath;
    safeImgPath.replace("'", "'\\''");

    QString ddCmd = QString("dd if='%1' of='%2' bs=%3 status=progress")
                        .arg(safeImgPath, target.path, bsCombo_->currentText());
    if (fsyncCheck_->isChecked()) ddCmd += " conv=fsync";
    if (directIoCheck_->isChecked()) ddCmd += " oflag=direct";

    scriptSteps << ddCmd << "sync";
    QString fullShellScript = scriptSteps.join(" && ");

    setUiLocked(true);
    progressBar_->setValue(0);
    logOutput_->clear();
    logOutput_->appendPlainText(trText("[*] Запуск записи...", "[*] Starting write...", "[*] Iniciando escritura..."));
    statusLabel_->setText(trText("Идёт запись...", "Writing...", "Escribiendo..."));

    if (ddProcess_) ddProcess_->deleteLater();
    ddProcess_ = new QProcess(this);
    ddProcess_->setProcessChannelMode(QProcess::MergedChannels);

    connect(ddProcess_, &QProcess::readyReadStandardOutput, this, &MainWindow::handleProcessOutput);
    connect(ddProcess_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &MainWindow::handleProcessFinished);

    if (geteuid() == 0) {
        ddProcess_->start("sh", {"-c", fullShellScript});
    } else {
        ddProcess_->start("pkexec", {"sh", "-c", fullShellScript});
    }
}

void MainWindow::handleProcessOutput() {
    if (!ddProcess_) return;
    QString output = QString::fromUtf8(ddProcess_->readAllStandardOutput());

    static QRegularExpression bytesRegex(R"((\d+)\s+bytes\s+\(([^)]+)\)\s+copied,\s+([\d.,]+\s+s,\s+[^\r\n]+))");
    auto matches = bytesRegex.globalMatch(output);

    QString lastStatus;
    uint64_t latestBytes = 0;

    while (matches.hasNext()) {
        auto match = matches.next();
        latestBytes = match.captured(1).toULongLong();
        lastStatus = trText("Записано: %1 (%2)", "Written: %1 (%2)", "Escrito: %1 (%2)")
                         .arg(match.captured(2), match.captured(3));
    }

    if (latestBytes > 0 && imageSizeBytes_ > 0) {
        int percent = static_cast<int>((latestBytes * 100ULL) / imageSizeBytes_);
        progressBar_->setValue(qBound(0, percent, 99));
        statusLabel_->setText(lastStatus);
    } else {
        QString cleaned = output.trimmed();
        if (!cleaned.isEmpty()) {
            logOutput_->appendPlainText(cleaned);
        }
    }
}

void MainWindow::handleProcessFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    setUiLocked(false);

    if (exitStatus == QProcess::NormalExit && exitCode == 0) {
        progressBar_->setValue(100);
        statusLabel_->setText(trText(
            "Готово! sync выполнен, флешку можно извлекать.",
            "Done! sync completed, safe to remove drive.",
            "¡Listo! sync completado, ya puedes retirar el dispositivo."
            ));
        logOutput_->appendPlainText(trText("[+] Успешно завершено.", "[+] Completed successfully.", "[+] Completado con éxito."));
        QMessageBox::information(
            this,
            trText("Готово", "Done", "Listo"),
            trText("Образ записан.", "Image written.", "Imagen escrita.")
            );
    } else if (exitCode == 126 || exitCode == 127) {
        statusLabel_->setText(trText("Авторизация отменена.", "Authorization cancelled.", "Autorización cancelada."));
        logOutput_->appendPlainText(trText("[!] pkexec отменён.", "[!] pkexec cancelled.", "[!] pkexec cancelado."));
    } else {
        statusLabel_->setText(trText("Ошибка при записи.", "Write error.", "Error de escritura."));
        logOutput_->appendPlainText(trText("[Ошибка] Код выхода: %1", "[Error] Exit code: %1", "[Error] Código de salida: %1").arg(exitCode));
        QMessageBox::critical(
            this,
            trText("Ошибка", "Error", "Error"),
            trText("Процесс завершился с ошибкой.", "Process exited with an error.", "El proceso finalizó con un error.")
            );
    }
}

void MainWindow::setUiLocked(bool locked) {
    langCombo_->setEnabled(!locked);
    imageEdit_->setEnabled(!locked);
    browseBtn_->setEnabled(!locked);
    deviceCombo_->setEnabled(!locked);
    refreshBtn_->setEnabled(!locked);
    bsCombo_->setEnabled(!locked);
    fsyncCheck_->setEnabled(!locked);
    directIoCheck_->setEnabled(!locked);
    writeBtn_->setEnabled(!locked);
    cancelBtn_->setEnabled(locked);
}