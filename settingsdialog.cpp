#include "settingsdialog.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QListWidget>
#include <QStackedWidget>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFormLayout>
#include <QDir>
#include <QCheckBox>
#include <QGroupBox>
#include <QTabWidget>
#include <QSpinBox>
#include <QMessageBox>
#include <QFileDialog>
#include "appsettings.h"
#include "plcmanager.h"
#include "lbtoolchain.h"
#include "mainwindow.h"
#include "commandmanager.h"
#include "logmanager.h"
#include "logdockwidget.h"
#include "rtusettingsdialog.h"
#include "discoverdockwidget.h"
#include "progtextview.h"


namespace {
bool sameToolchainPath(const QString &a, const QString &b)
{
    const QString ca = QDir::cleanPath(a);
    const QString cb = QDir::cleanPath(b);
#ifdef Q_OS_WIN
    return ca.compare(cb, Qt::CaseInsensitive) == 0;
#else
    return ca == cb;
#endif
}
}

SettingsDialog::SettingsDialog(QWidget *parent)
    :QDialog(parent), p_mainWindow(qobject_cast<MainWindow*>(parent))
{
    setupUi();
    setModal(true);
}

void SettingsDialog::onCategoryChanged(int index)
{
    if (pagesContainer && index >= 0 && index < pagesContainer->count()) {
        pagesContainer->setCurrentIndex(index);
    }
}

void SettingsDialog::saveSettings()
{
    if (strategyCombo)
        updateSettings(strategyCombo,
                       strategyCombo->currentData().toInt(),
                       AppSettings::getFirmwareStrtegy(),
                       AppSettings::setFirmwareStrtegy);

    if (ignoreCpuModuleCheck) {
        updateSettings(ignoreCpuModuleCheck,
                       ignoreCpuModuleCheck->isChecked(),
                       AppSettings::getFirmwareIgnoreCPU(),
                       AppSettings::setFirmwareIgnoreCPU);
    }

    if(flowLevelCombo){
        updateSettings(flowLevelCombo,
                       flowLevelCombo->currentData().toInt(),
                       AppSettings::getMaxFlowLevel(),
                       AppSettings::setMaxFlowLevel);
    }

    if(styleYamlCombo){
        updateSettings(styleYamlCombo,
                       styleYamlCombo->currentData().toInt(),
                       AppSettings::getStyleYamlArray(),
                       AppSettings::setStyleYamlArray);
    }

    if(autoIndentCheck){
        updateSettings(autoIndentCheck,
                       autoIndentCheck->isChecked(),
                       AppSettings::getAutoIndentYaml(),
                       AppSettings::setAutoIndentYaml);
    }

    if (colorRootKeysCombo) {
        updateSettings(colorRootKeysCombo, colorRootKeysCombo->currentData().toInt(),
                       AppSettings::getColorRootKeys(), AppSettings::setColorRootKeys);
    }
    if (colorInnerKeysCombo) {
        updateSettings(colorInnerKeysCombo, colorInnerKeysCombo->currentData().toInt(),
                       AppSettings::getColorInnerKeys(), AppSettings::setColorInnerKeys);
    }
    if (colorPunctuationCombo) {
        updateSettings(colorPunctuationCombo, colorPunctuationCombo->currentData().toInt(),
                       AppSettings::getColorPunctuation(), AppSettings::setColorPunctuation);
    }
    if (colorValuesCombo) {
        updateSettings(colorValuesCombo, colorValuesCombo->currentData().toInt(),
                       AppSettings::getColorValues(), AppSettings::setColorValues);
    }
    if (colorListsCombo) {
        updateSettings(colorListsCombo, colorListsCombo->currentData().toInt(),
                       AppSettings::getColorLists(), AppSettings::setColorLists);
    }
    if (colorStringsCombo) {
        updateSettings(colorStringsCombo, colorStringsCombo->currentData().toInt(),
                       AppSettings::getColorStrings(), AppSettings::setColorStrings);
    }
    if (colorCommentsCombo) {
        updateSettings(colorCommentsCombo, colorCommentsCombo->currentData().toInt(),
                       AppSettings::getColorComments(), AppSettings::setColorComments);
    }
    if (colorCKeywordCombo) {
        updateSettings(colorCKeywordCombo, colorCKeywordCombo->currentData().toInt(),
                       AppSettings::getColorCKeyword(), AppSettings::setColorCKeyword);
    }
    if (colorCTypeCombo) {
        updateSettings(colorCTypeCombo, colorCTypeCombo->currentData().toInt(),
                       AppSettings::getColorCType(), AppSettings::setColorCType);
    }
    if (colorCNumberCombo) {
        updateSettings(colorCNumberCombo, colorCNumberCombo->currentData().toInt(),
                       AppSettings::getColorCNumber(), AppSettings::setColorCNumber);
    }
    if (colorCStringCombo) {
        updateSettings(colorCStringCombo, colorCStringCombo->currentData().toInt(),
                       AppSettings::getColorCString(), AppSettings::setColorCString);
    }
    if (colorCCommentCombo) {
        updateSettings(colorCCommentCombo, colorCCommentCombo->currentData().toInt(),
                       AppSettings::getColorCComment(), AppSettings::setColorCComment);
    }
    if (colorCPreprocessorCombo) {
        updateSettings(colorCPreprocessorCombo, colorCPreprocessorCombo->currentData().toInt(),
                       AppSettings::getColorCPreprocessor(), AppSettings::setColorCPreprocessor);
    }
    if (colorStKeywordCombo) {
        updateSettings(colorStKeywordCombo, colorStKeywordCombo->currentData().toInt(),
                       AppSettings::getColorStKeyword(), AppSettings::setColorStKeyword);
    }
    if (colorStTypeCombo) {
        updateSettings(colorStTypeCombo, colorStTypeCombo->currentData().toInt(),
                       AppSettings::getColorStType(), AppSettings::setColorStType);
    }
    if (colorStNumberCombo) {
        updateSettings(colorStNumberCombo, colorStNumberCombo->currentData().toInt(),
                       AppSettings::getColorStNumber(), AppSettings::setColorStNumber);
    }
    if (colorStStringCombo) {
        updateSettings(colorStStringCombo, colorStStringCombo->currentData().toInt(),
                       AppSettings::getColorStString(), AppSettings::setColorStString);
    }
    if (colorStCommentCombo) {
        updateSettings(colorStCommentCombo, colorStCommentCombo->currentData().toInt(),
                       AppSettings::getColorStComment(), AppSettings::setColorStComment);
    }
    if (p_mainWindow) {
        const QList<ProgTextView*> progDocks = p_mainWindow->getProgDocks();
        for (ProgTextView *dock : progDocks) {
            if (dock)
                dock->reloadHighlighterColors();
        }
    }
    if (appLogLevelCombo) {
        updateSettings(appLogLevelCombo,
                       appLogLevelCombo->currentData().toInt(),
                       AppSettings::getAppMinLogLevel(),
                       [](int newValue) {
                           AppSettings::setAppMinLogLevel(newValue);
                           LogManager::setAppMinLevel(static_cast<LogManager::Level>(newValue));
                       });
    }
    if (plcLogLevelCombo) {
        updateSettings(plcLogLevelCombo,
                       plcLogLevelCombo->currentData().toInt(),
                       AppSettings::getPlcMinLogLevel(),
                       [](int newValue) {
                           AppSettings::setPlcMinLogLevel(newValue);
                           LogManager::setPlcMinLevel(static_cast<LogManager::Level>(newValue));
                       });
    }
    if (maxLogBlockSpin) {
        updateSettings(maxLogBlockSpin,
                       maxLogBlockSpin->value(),
                       AppSettings::getMaxLogBlockCount(),
                       [this](int newValue) {
                           AppSettings::setMaxLogBlockCount(newValue);
                           if (p_mainWindow && p_mainWindow->getLogDock())
                               p_mainWindow->getLogDock()->setLogMaximumBlockCount(newValue);
                       });
    }

    if (languageCombo) {
        updateSettings(languageCombo,
                       languageCombo->currentData().toString(),
                       AppSettings::getAppLanguage(),
                       [this](const QString &newLang){
                           AppSettings::setAppLanguage(newLang);
                           QMessageBox::information(this, tr("Смена языка"),
                                                    tr("Язык интерфейса изменен. Пожалуйста, перезапустите приложение для применения изменений."));
                       });
    }

    if (maxFirmwareRetriesSpin) {
        updateSettings(maxFirmwareRetriesSpin,
                       maxFirmwareRetriesSpin->value(),
                       AppSettings::getMaxFirmwareRetries(),
                       AppSettings::setMaxFirmwareRetries);
    }

    if (maxConfigReadRetriesSpin) {
        updateSettings(maxConfigReadRetriesSpin,
                       maxConfigReadRetriesSpin->value(),
                       AppSettings::getMaxConfigReadRetries(),
                       AppSettings::setMaxConfigReadRetries);
    }
}

void SettingsDialog::setupUi()
{
    setWindowTitle(tr("Настройки"));
    resize(800, 500);
    setMinimumSize(700, 400);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(10);

    auto *contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(10);

    sidebarMenu = new QListWidget(this);
    sidebarMenu->setFixedWidth(170);
    sidebarMenu->setFrameShape(QFrame::StyledPanel);

    sidebarMenu->setStyleSheet(
        "QListWidget {"
        "   border: 1px solid #c0c0c0;"
        "   background-color: #ffffff;"
        "   outline: 0;"
        "   padding: 2px;"
        "}"
        "QListWidget::item {"
        "   padding: 8px 6px;"
        "   border-radius: 2px;"
        "   color: #333333;"
        "}"
        "QListWidget::item:selected {"
        "   background-color: #0056b3;"
        "   color: white;"
        "}"
        "QListWidget::item:hover:!selected {"
        "   background-color: #f0f0f0;"
        "}"
        );

    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_ArrowUp), tr("Прошивка")));
    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_FileIcon), tr("YAML")));
    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_FileDialogDetailedView), tr("Программы")));
    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_ComputerIcon), tr("Тулчейн")));
    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_FileDialogContentsView), tr("Логи")));
    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_MessageBoxInformation), tr("Язык")));
    sidebarMenu->addItem(new QListWidgetItem(
        style()->standardIcon(QStyle::SP_DriveNetIcon), tr("RTU Mode")));

    contentLayout->addWidget(sidebarMenu);
    pagesContainer = new QStackedWidget(this);
    pagesContainer->setFrameShape(QFrame::NoFrame);

    pagesContainer->addWidget(createFirmwareSettings());
    pagesContainer->addWidget(createYAMLSettings());
    pagesContainer->addWidget(createProgramSettings());
    pagesContainer->addWidget(createToolchainSettings());
    pagesContainer->addWidget(createLogSettings());
    pagesContainer->addWidget(createLanguageSettings());
    pagesContainer->addWidget(createRtuSettings());

    contentLayout->addWidget(pagesContainer, 1);
    mainLayout->addLayout(contentLayout, 1);

    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply,
        this
        );
    QPushButton *cancelButton = buttonBox->button(QDialogButtonBox::Cancel);
    if (cancelButton) {
        cancelButton->setDefault(true);
        cancelButton->setFocus();
    }
    buttonBox->button(QDialogButtonBox::Ok)->setText(tr("ОК"));
    buttonBox->button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
    buttonBox->button(QDialogButtonBox::Apply)->setText(tr("Применить"));
    mainLayout->addWidget(buttonBox);

    connect(sidebarMenu, &QListWidget::currentRowChanged, this, &SettingsDialog::onCategoryChanged);
    connect(buttonBox, &QDialogButtonBox::clicked, this, [this, buttonBox](QAbstractButton *button) {
        QDialogButtonBox::StandardButton stdBtn = buttonBox->standardButton(button);
        if (stdBtn == QDialogButtonBox::Ok) {
            saveSettings();
            accept();
        }
        else if (stdBtn == QDialogButtonBox::Cancel) {
            reject();
        }
        else if (stdBtn == QDialogButtonBox::Apply) {
            saveSettings();
        }
    });
    sidebarMenu->setCurrentRow(0);
}

QWidget *SettingsDialog::createFirmwareSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Настройки прошивки устройств</h3>"), page));

    auto *formLayout = new QFormLayout();
    formLayout->setContentsMargins(0, 5, 0, 5);
    formLayout->setSpacing(8);
    formLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    auto *btnOpenRepoDialog = new QPushButton(tr("Репозиторий прошивок..."), page);
    btnOpenRepoDialog->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    QPushButton *resetRepoBtn = nullptr;
    QLabel *repoStatusLabel = nullptr;
    auto repoRow = createSettingsLine(btnOpenRepoDialog, &resetRepoBtn, &repoStatusLabel);
    updateRepoStatusLabel(repoStatusLabel);
    formLayout->addRow(tr("Репозиторий:"), repoRow);
    connect(btnOpenRepoDialog, &QPushButton::clicked, this, [this, repoStatusLabel]() {
        p_mainWindow->editFirmwareRepositorySettings();

    });
    connect(CommandManager::instance()->getFirmwareAnalyzer(),
            &firmwareAnalyzer::updated,
            this,[this, repoStatusLabel](){
                updateRepoStatusLabel(repoStatusLabel);
    });
    connect(resetRepoBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearFirmwareRepositoryRoot();
        p_mainWindow->editFirmwareRepositorySettings(true);
    });

    strategyCombo = new QComboBox(page);
    strategyCombo->setMinimumWidth(150);
    strategyCombo->addItem(tr("Только XZ (.bin.xz)"),  0);
    strategyCombo->addItem(tr("Только BIN (.bin)"),    1);
    strategyCombo->addItem(tr("Сначала XZ"),           2);
    strategyCombo->addItem(tr("Сначала BIN"),          3);
    strategyCombo->setCurrentIndex(AppSettings::getFirmwareStrtegy());
    QPushButton *resetDefaultStrategy = nullptr;
    auto strategyRow = createSettingsLine(strategyCombo, &resetDefaultStrategy);
    formLayout->addRow(tr("Стратегия:"), strategyRow);
    connect(resetDefaultStrategy, &QPushButton::clicked, this, [this](){
        AppSettings::clearFirmwareStrtegy();
        strategyCombo->setCurrentIndex(AppSettings::getFirmwareStrtegy());
    });

    ignoreCpuModuleCheck = new QCheckBox(tr("Игнорировать процессорный модуль при групповой прошивке"), page);
    ignoreCpuModuleCheck->setChecked(AppSettings::getFirmwareIgnoreCPU());
    QPushButton *resetDefaultCpuIgnore = nullptr;
    auto ignoreCpuModuleRow = createSettingsLine(ignoreCpuModuleCheck, &resetDefaultCpuIgnore);
    formLayout->addRow(QString(), ignoreCpuModuleRow);
    connect(resetDefaultCpuIgnore, &QPushButton::clicked, this, [this](){
        AppSettings::clearFirmwareIgnoreCPU();
        ignoreCpuModuleCheck->setChecked(AppSettings::getFirmwareIgnoreCPU());
    });

    auto *retriesGroupBox = new QGroupBox(tr("Повторные запросы"), page);
    auto *groupFormLayout = new QFormLayout(retriesGroupBox);
    groupFormLayout->setContentsMargins(10, 15, 10, 10);
    groupFormLayout->setSpacing(8);
    groupFormLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    // Повторы при прошивке
    maxFirmwareRetriesSpin = new QSpinBox(page);
    maxFirmwareRetriesSpin->setMinimumWidth(150);
    maxFirmwareRetriesSpin->setRange(0, 5);
    maxFirmwareRetriesSpin->setValue(AppSettings::getMaxFirmwareRetries());
    QPushButton *resetMaxFirmwareRetriesBtn = nullptr;
    auto maxFirmwareRetriesRow = createSettingsLine(maxFirmwareRetriesSpin, &resetMaxFirmwareRetriesBtn);
    groupFormLayout->addRow(tr("При прошивке:"), maxFirmwareRetriesRow);
    connect(resetMaxFirmwareRetriesBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearMaxFirmwareRetries();
        maxFirmwareRetriesSpin->setValue(AppSettings::getMaxFirmwareRetries());
    });

    // Повторы при чтении конфигурации
    maxConfigReadRetriesSpin = new QSpinBox(page);
    maxConfigReadRetriesSpin->setMinimumWidth(150);
    maxConfigReadRetriesSpin->setRange(0, 5);
    maxConfigReadRetriesSpin->setValue(AppSettings::getMaxConfigReadRetries());
    QPushButton *resetMaxConfigReadRetriesBtn = nullptr;
    auto maxConfigReadRetriesRow = createSettingsLine(maxConfigReadRetriesSpin, &resetMaxConfigReadRetriesBtn);
    groupFormLayout->addRow(tr("При чтении конфигурации:"), maxConfigReadRetriesRow);
    connect(resetMaxConfigReadRetriesBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearMaxConfigReadRetries();
        maxConfigReadRetriesSpin->setValue(AppSettings::getMaxConfigReadRetries());
    });

    layout->addLayout(formLayout);
    layout->addWidget(retriesGroupBox);
    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::createYAMLSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Настройки представления YAML</h3>"), page));

    auto *formLayout = new QFormLayout();
    formLayout->setContentsMargins(0, 5, 0, 5);
    formLayout->setSpacing(8);
    formLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    flowLevelCombo = new QComboBox(page);
    flowLevelCombo->setMinimumWidth(150);
    for (int i = 1; i <= 5; ++i)
        flowLevelCombo->addItem(QString::number(i), i);
    flowLevelCombo->setCurrentIndex(flowLevelCombo->findData(AppSettings::getMaxFlowLevel()));
    QPushButton *resetFlowLevelButton = nullptr;
    auto resetFlowLevelRow = createSettingsLine(flowLevelCombo, &resetFlowLevelButton);
    formLayout->addRow(tr("Уровень компактного представления"), resetFlowLevelRow);
    connect(resetFlowLevelButton, &QPushButton::clicked, this, [this](){
        AppSettings::clearMaxFlowLevel();
        flowLevelCombo->setCurrentIndex(flowLevelCombo->findData(AppSettings::getMaxFlowLevel()));
    });

    styleYamlCombo = new QComboBox(page);
    styleYamlCombo->setMinimumWidth(150);
    styleYamlCombo->addItem(tr("Блочный"),   1);
    styleYamlCombo->addItem(tr("Компактный"),2);
    styleYamlCombo->setCurrentIndex(styleYamlCombo->findData(AppSettings::getStyleYamlArray()));
    QPushButton *resetStyleYamlButton = nullptr;
    auto resetStyleYamlRow = createSettingsLine(styleYamlCombo, &resetStyleYamlButton);
    formLayout->addRow(tr("Тип представления списков"), resetStyleYamlRow);
    connect(resetStyleYamlButton, &QPushButton::clicked, this, [this](){
        AppSettings::clearStyleYamlArray();
        styleYamlCombo->setCurrentIndex(styleYamlCombo->findData(AppSettings::getStyleYamlArray()));
    });

    autoIndentCheck = new QCheckBox(tr("Авто отступ по Enter"), page);
    autoIndentCheck->setChecked(AppSettings::getAutoIndentYaml());
    QPushButton *resetAutoIndentCheck = nullptr;
    auto autoIndentCheckRow = createSettingsLine(autoIndentCheck, &resetAutoIndentCheck);
    formLayout->addRow(QString(), autoIndentCheckRow);
    connect(resetAutoIndentCheck, &QPushButton::clicked, this, [this](){
        AppSettings::clearAutoIndentYaml();
        autoIndentCheck->setChecked(AppSettings::getAutoIndentYaml());
    });

    auto *colorGroupBox = new QGroupBox(tr("Цвета подсветки синтаксиса"), page);
    // Внутри GroupBox создаем свой собственный FormLayout для выравнивания
    auto *groupFormLayout = new QFormLayout(colorGroupBox);
    groupFormLayout->setContentsMargins(10, 15, 10, 10); // Внутренние отступы от рамки
    groupFormLayout->setSpacing(8);
    groupFormLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    QList<ColorItem> colors = {
        { tr("Черный"), Qt::black },
        { tr("Белый"), Qt::white },
        { tr("Темно-серый"), Qt::darkGray },
        { tr("Серый"), Qt::gray },
        { tr("Светло-серый"), Qt::lightGray },
        { tr("Красный"), Qt::red },
        { tr("Темно-красный"), Qt::darkRed },
        { tr("Зеленый"), Qt::green },
        { tr("Темно-зеленый"), Qt::darkGreen },
        { tr("Синий"), Qt::blue },
        { tr("Темно-синий"), Qt::darkBlue },
        { tr("Голубой/Бирюзовый"), Qt::cyan },
        { tr("Темно-бирюзовый"), Qt::darkCyan },
        { tr("Пурпурный"), Qt::magenta },
        { tr("Темно-пурпурный"), Qt::darkMagenta },
        { tr("Желтый"), Qt::yellow },
        { tr("Темно-желтый (Горчичный)"), Qt::darkYellow }
    };
    auto createColorRow = [this, page, groupFormLayout, &colors](const QString &label, QComboBox **combo, int (*getter)(), void (*clearer)()) {
        *combo = new QComboBox(page);
        (*combo)->setMinimumWidth(200);
        populateColorComboBox(*combo, getter(), colors);
        QPushButton *resetBtn = nullptr;
        groupFormLayout->addRow(label, createSettingsLine(*combo, &resetBtn));
        connect(resetBtn, &QPushButton::clicked, this, [this, combo, getter, clearer](){
            clearer();
            int idx = (*combo)->findData(getter());
            if (idx != -1) (*combo)->setCurrentIndex(idx);
        });
    };
    createColorRow(tr("Корневые ключи:"), &colorRootKeysCombo, AppSettings::getColorRootKeys, AppSettings::clearColorRootKeys);
    createColorRow(tr("Внутренние ключи:"), &colorInnerKeysCombo, AppSettings::getColorInnerKeys, AppSettings::clearColorInnerKeys);
    createColorRow(tr("Разделители:"), &colorPunctuationCombo, AppSettings::getColorPunctuation, AppSettings::clearColorPunctuation);
    createColorRow(tr("Одиночные значения:"), &colorValuesCombo, AppSettings::getColorValues, AppSettings::clearColorValues);
    createColorRow(tr("Списки и массивы:"), &colorListsCombo, AppSettings::getColorLists, AppSettings::clearColorLists);
    createColorRow(tr("Строки в кавычках:"), &colorStringsCombo, AppSettings::getColorStrings, AppSettings::clearColorStrings);
    createColorRow(tr("Комментарии:"), &colorCommentsCombo, AppSettings::getColorComments, AppSettings::clearColorComments);

    layout->addLayout(formLayout);
    layout->addWidget(colorGroupBox);

    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::createProgramSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Цвета подсветки синтаксиса</h3>"), page));

    QList<ColorItem> colors = {
        { tr("Черный"), Qt::black },
        { tr("Белый"), Qt::white },
        { tr("Темно-серый"), Qt::darkGray },
        { tr("Серый"), Qt::gray },
        { tr("Светло-серый"), Qt::lightGray },
        { tr("Красный"), Qt::red },
        { tr("Темно-красный"), Qt::darkRed },
        { tr("Зеленый"), Qt::green },
        { tr("Темно-зеленый"), Qt::darkGreen },
        { tr("Синий"), Qt::blue },
        { tr("Темно-синий"), Qt::darkBlue },
        { tr("Голубой/Бирюзовый"), Qt::cyan },
        { tr("Темно-бирюзовый"), Qt::darkCyan },
        { tr("Пурпурный"), Qt::magenta },
        { tr("Темно-пурпурный"), Qt::darkMagenta },
        { tr("Желтый"), Qt::yellow },
        { tr("Темно-желтый (Горчичный)"), Qt::darkYellow }
    };

    auto *tabWidget = new QTabWidget(page);

    auto *cTab = new QWidget(tabWidget);
    auto *cFormLayout = new QFormLayout(cTab);
    cFormLayout->setContentsMargins(10, 10, 10, 10);
    cFormLayout->setSpacing(8);
    cFormLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    auto *stTab = new QWidget(tabWidget);
    auto *stFormLayout = new QFormLayout(stTab);
    stFormLayout->setContentsMargins(10, 10, 10, 10);
    stFormLayout->setSpacing(8);
    stFormLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    auto createColorRow = [this, page, &colors](QFormLayout *formLayout, const QString &label,
                                                QComboBox **combo, int (*getter)(), void (*clearer)()) {
        *combo = new QComboBox(page);
        (*combo)->setMinimumWidth(150);
        populateColorComboBox(*combo, getter(), colors);
        QPushButton *resetBtn = nullptr;
        formLayout->addRow(label, createSettingsLine(*combo, &resetBtn));
        connect(resetBtn, &QPushButton::clicked, this, [combo, getter, clearer]() {
            clearer();
            const int idx = (*combo)->findData(getter());
            if (idx != -1)
                (*combo)->setCurrentIndex(idx);
        });
    };

    createColorRow(cFormLayout, tr("Ключевые слова:"), &colorCKeywordCombo,
                   AppSettings::getColorCKeyword, AppSettings::clearColorCKeyword);
    createColorRow(cFormLayout, tr("Типы:"), &colorCTypeCombo,
                   AppSettings::getColorCType, AppSettings::clearColorCType);
    createColorRow(cFormLayout, tr("Числа:"), &colorCNumberCombo,
                   AppSettings::getColorCNumber, AppSettings::clearColorCNumber);
    createColorRow(cFormLayout, tr("Строки:"), &colorCStringCombo,
                   AppSettings::getColorCString, AppSettings::clearColorCString);
    createColorRow(cFormLayout, tr("Комментарии:"), &colorCCommentCombo,
                   AppSettings::getColorCComment, AppSettings::clearColorCComment);
    createColorRow(cFormLayout, tr("Препроцессор:"), &colorCPreprocessorCombo,
                   AppSettings::getColorCPreprocessor, AppSettings::clearColorCPreprocessor);

    createColorRow(stFormLayout, tr("Ключевые слова:"), &colorStKeywordCombo,
                   AppSettings::getColorStKeyword, AppSettings::clearColorStKeyword);
    createColorRow(stFormLayout, tr("Типы:"), &colorStTypeCombo,
                   AppSettings::getColorStType, AppSettings::clearColorStType);
    createColorRow(stFormLayout, tr("Числа:"), &colorStNumberCombo,
                   AppSettings::getColorStNumber, AppSettings::clearColorStNumber);
    createColorRow(stFormLayout, tr("Строки:"), &colorStStringCombo,
                   AppSettings::getColorStString, AppSettings::clearColorStString);
    createColorRow(stFormLayout, tr("Комментарии:"), &colorStCommentCombo,
                   AppSettings::getColorStComment, AppSettings::clearColorStComment);

    tabWidget->addTab(cTab, tr("C"));
    tabWidget->addTab(stTab, tr("ST"));
    layout->addWidget(tabWidget);
    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::createToolchainSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Тулчейн xtensa-esp-elf</h3>"), page));

    auto *formLayout = new QFormLayout();
    formLayout->setContentsMargins(0, 5, 0, 5);
    formLayout->setSpacing(8);
    formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto *versionLabel = new QLabel(lbtoolchain::version(), page);
    versionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    formLayout->addRow(tr("Версия:"), versionLabel);

    auto *gccLabel = new QLabel(lbtoolchain::gccNeed(), page);
    gccLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    formLayout->addRow(tr("Требуемый gcc:"), gccLabel);

    toolchainStatusLabel = new QLabel(page);
    toolchainStatusLabel->setWordWrap(true);
    toolchainStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    formLayout->addRow(tr("Статус:"), toolchainStatusLabel);

    toolchainBinLabel = new QLabel(page);
    toolchainBinLabel->setWordWrap(true);
    toolchainBinLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolchainBinLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    formLayout->addRow(tr("Используемый bin:"), toolchainBinLabel);

    const QString cacheText = QDir::toNativeSeparators(lbtoolchain::cacheRoot());
    auto *cacheLabel = new QLabel(cacheText, page);
    cacheLabel->setWordWrap(true);
    cacheLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    cacheLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    cacheLabel->setToolTip(cacheText);
    formLayout->addRow(tr("Путь кэша:"), cacheLabel);

    layout->addLayout(formLayout);

    toolchainExternalLabel = new QLabel(page);
    toolchainExternalLabel->setWordWrap(true);
    toolchainExternalLabel->setStyleSheet("color: #b26a00;");
    layout->addWidget(toolchainExternalLabel);

    auto *buttonsLayout = new QHBoxLayout();
    buttonsLayout->setContentsMargins(0, 0, 0, 0);
    buttonsLayout->setSpacing(8);

    btnToolchainInstall = new QPushButton(tr("Установить"), page);
    btnToolchainInstallFromArchive = new QPushButton(tr("Установить из архива…"), page);
    btnToolchainVerify = new QPushButton(tr("Проверить"), page);
    btnToolchainRemove = new QPushButton(tr("Удалить"), page);

    buttonsLayout->addWidget(btnToolchainInstall);
    buttonsLayout->addWidget(btnToolchainInstallFromArchive);
    buttonsLayout->addWidget(btnToolchainVerify);
    buttonsLayout->addWidget(btnToolchainRemove);
    buttonsLayout->addStretch();
    layout->addLayout(buttonsLayout);
    layout->addStretch();

    auto *mgr = plcManager::instanse();

    connect(btnToolchainInstall, &QPushButton::clicked, this, [mgr]() {
        mgr->installToolchain();
    });

    connect(btnToolchainInstallFromArchive, &QPushButton::clicked, this, [this, mgr]() {
        const QString file = QFileDialog::getOpenFileName(
            this, tr("Выбрать архив тулчейна"), QString(),
            tr("Архивы тулчейна (*.zip *.tar.xz *.tar.gz *.tar.bz2);;Все файлы (*)"));
        if (file.isEmpty())
            return;
        lbtoolchain::request req;
        req.fromFile = file;
        mgr->installToolchain(req);
    });

    connect(btnToolchainVerify, &QPushButton::clicked, this, [mgr]() {
        mgr->verifyToolchain();
    });

    connect(btnToolchainRemove, &QPushButton::clicked, this, [this, mgr]() {
        const QString text = tr("Удалить установленный тулчейн и все сохранённые "
                                "архивы из кэша?\n%1")
                                 .arg(QDir::toNativeSeparators(lbtoolchain::cacheRoot()));
        if (QMessageBox::question(this, tr("Удаление тулчейна"), text,
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
        mgr->removeToolchain();
    });

    connect(mgr, &plcManager::toolchainOperationStarted, this,
            [this](plcManager::ToolchainOperation) { updateToolchainUi(); });
    connect(mgr, &plcManager::toolchainStageChanged, this,
            [this](lbtoolchain::Stage) { updateToolchainUi(); });
    connect(mgr, &plcManager::toolchainProgressChanged, this,
            [this, mgr](qint64 received, qint64 total) {
                if (!toolchainStatusLabel
                    || mgr->currentToolchainOperation() != plcManager::ToolchainOperation::Install)
                    return;
                const int percent = total > 0
                    ? qBound(0, static_cast<int>((received * 100) / total), 100)
                    : 0;
                if (mgr->toolchainStage() == lbtoolchain::Stage::Downloading)
                    toolchainStatusLabel->setToolTip(
                        tr("Загрузка архива тулчейна: %1%").arg(percent));
                else if (mgr->toolchainStage() == lbtoolchain::Stage::Hashing)
                    toolchainStatusLabel->setToolTip(
                        tr("Проверка SHA-256 архива: %1%").arg(percent));
            });
    connect(mgr, &plcManager::toolchainStatusChanged,
            this, &SettingsDialog::updateToolchainUi);
    connect(mgr, &plcManager::toolchainOperationFinished, this,
            [this](plcManager::ToolchainOperation, bool, bool, const QString &) {
                updateToolchainUi();
            });
    connect(mgr, &plcManager::programOperationStarted, this,
            [this](plcManager::ProgramOperation) { updateToolchainUi(); });
    connect(mgr, &plcManager::programOperationFinished, this,
            [this](plcManager::ProgramOperation, int) { updateToolchainUi(); });

    updateToolchainUi();
    return page;
}

void SettingsDialog::updateToolchainUi()
{
    if (!toolchainStatusLabel || !btnToolchainInstall)
        return;

    auto *mgr = plcManager::instanse();
    const bool busy = mgr->isToolchainOperationRunning();
    const bool programBusy = mgr->isProgramOperationRunning();
    const bool installed = lbtoolchain::isInstalled();
    const bool cacheExists = QDir(lbtoolchain::cacheRoot()).exists();

    QString statusText;
    QString statusTip;
    QString statusColor = "#6c757d";
    if (busy) {
        switch (mgr->currentToolchainOperation()) {
        case plcManager::ToolchainOperation::Install:
            statusText = tr("Идёт установка…");
            break;
        case plcManager::ToolchainOperation::Verify:
            statusText = tr("Идёт проверка…");
            statusTip = tr("Проверка тулчейна…");
            break;
        case plcManager::ToolchainOperation::Remove:
            statusText = tr("Идёт удаление…");
            statusTip = tr("Удаление тулчейна…");
            break;
        case plcManager::ToolchainOperation::None:
            statusText = tr("Идёт операция…");
            break;
        }
        statusColor = "#0056b3";

        if (mgr->currentToolchainOperation() == plcManager::ToolchainOperation::Install) {
            const qint64 received = mgr->toolchainProgressReceived();
            const qint64 total = mgr->toolchainProgressTotal();
            const int percent = total > 0
                ? qBound(0, static_cast<int>((received * 100) / total), 100)
                : 0;
            switch (mgr->toolchainStage()) {
            case lbtoolchain::Stage::Checking:
                statusTip = tr("Подготовка к установке…");
                break;
            case lbtoolchain::Stage::Downloading:
                statusTip = tr("Загрузка архива тулчейна: %1%").arg(percent);
                break;
            case lbtoolchain::Stage::Hashing:
                statusTip = tr("Проверка SHA-256 архива: %1%").arg(percent);
                break;
            case lbtoolchain::Stage::Unpacking:
                statusTip = tr("Распаковка архива тулчейна…");
                break;
            case lbtoolchain::Stage::Validating:
                statusTip = tr("Проверка тулчейна…");
                break;
            case lbtoolchain::Stage::Committing:
                statusTip = tr("Завершение установки…");
                break;
            case lbtoolchain::Stage::Idle:
            case lbtoolchain::Stage::Done:
            case lbtoolchain::Stage::Failed:
            case lbtoolchain::Stage::Cancelled:
                if (statusTip.isEmpty())
                    statusTip = tr("Установка тулчейна…");
                break;
            }
        }
    } else {
        const lbtoolchain::status st = mgr->toolchainStatus();
        const QString lastError = mgr->toolchainLastError();
        if (st.installed) {
            if (!st.gccVersion.isEmpty()) {
                statusText = tr("Установлен и проверен (gcc %1)").arg(st.gccVersion);
            } else {
                statusText = tr("Установлен");
            }
            statusColor = "#198754";
        } else if (!st.error.isEmpty()) {
            statusText = tr("Проверка не пройдена: %1").arg(st.error);
            statusColor = "#b02a37";
        } else if (!lastError.isEmpty()) {
            statusText = tr("Ошибка: %1").arg(lastError);
            statusColor = "#b02a37";
        } else if (installed) {
            statusText = tr("Установлен (проверка не выполнялась)");
            statusColor = "#198754";
        } else {
            statusText = tr("Не установлен");
        }
    }
    toolchainStatusLabel->setText(statusText);
    toolchainStatusLabel->setToolTip(statusTip);
    toolchainStatusLabel->setStyleSheet(QString("color: %1;").arg(statusColor));

    QString resolveError;
    const QString bin = lbtoolchain::resolve(QString(), &resolveError);
    const bool external = !bin.isEmpty()
                          && !sameToolchainPath(bin, lbtoolchain::binDir());
    if (bin.isEmpty()) {
        toolchainBinLabel->setText(
            resolveError.isEmpty() ? tr("не найден") : resolveError);
        toolchainBinLabel->setToolTip(QString());
    } else {
        const QString binText = QDir::toNativeSeparators(bin);
        toolchainBinLabel->setText(binText);
        toolchainBinLabel->setToolTip(binText);
    }

    if (external) {
        toolchainExternalLabel->setText(
            tr("Обнаружен внешний тулчейн. Управление установкой и удалением "
               "относится только к кэшу lbmbc; внешние тулчейны "
               "(LB_TOOLCHAIN_DIR, ~/.espressif, PATH) не изменяются."));
        toolchainExternalLabel->setVisible(true);
    } else {
        toolchainExternalLabel->clear();
        toolchainExternalLabel->setVisible(false);
    }

    btnToolchainInstall->setEnabled(!busy && !programBusy && !installed);
    btnToolchainInstallFromArchive->setEnabled(!busy && !programBusy);
    btnToolchainVerify->setEnabled(!busy && installed);
    btnToolchainRemove->setEnabled(!busy && !programBusy && (installed || cacheExists));
}

QWidget *SettingsDialog::createLogSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Настройки логирвания</h3>"), page));

    auto *formLayout = new QFormLayout();
    formLayout->setContentsMargins(0, 5, 0, 5);
    formLayout->setSpacing(8);
    formLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    auto setupLogLevelCombo = [page](QComboBox **combo, int currentLevel) {
        *combo = new QComboBox(page);
        (*combo)->setMinimumWidth(150);
        (*combo)->addItem(tr("Критический (Critical)"), 0);
        (*combo)->addItem(tr("Авария (Alarm)"),       1);
        (*combo)->addItem(tr("Предупреждение (Warning)"), 2);
        (*combo)->addItem(tr("Инфо (Info)"),          3);
        (*combo)->addItem(tr("Отладка (Debug)"),       4);

        int idx = (*combo)->findData(currentLevel);
        if (idx != -1) (*combo)->setCurrentIndex(idx);
    };

    // 1. Настройка для Application
    setupLogLevelCombo(&appLogLevelCombo, AppSettings::getAppMinLogLevel());
    QPushButton *resetAppLogBtn = nullptr;
    auto appLogRow = createSettingsLine(appLogLevelCombo, &resetAppLogBtn);
    formLayout->addRow(tr("Логи Приложения (App):"), appLogRow);

    connect(resetAppLogBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearAppMinLogLevel();
        // После сброса в ini-файле вернется дефолтное значение (обычно Info = 3)
        int idx = appLogLevelCombo->findData(AppSettings::getAppMinLogLevel());
        if (idx != -1) appLogLevelCombo->setCurrentIndex(idx);
    });

    // 2. Настройка для PLC
    setupLogLevelCombo(&plcLogLevelCombo, AppSettings::getPlcMinLogLevel());
    QPushButton *resetPlcLogBtn = nullptr;
    auto plcLogRow = createSettingsLine(plcLogLevelCombo, &resetPlcLogBtn);
    formLayout->addRow(tr("Логи Контроллера (PLC):"), plcLogRow);

    connect(resetPlcLogBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearPlcMinLogLevel();
        int idx = plcLogLevelCombo->findData(AppSettings::getPlcMinLogLevel());
        if (idx != -1) plcLogLevelCombo->setCurrentIndex(idx);
    });

    // 3. Настройка максимального количества строк
    maxLogBlockSpin = new QSpinBox(page);
    maxLogBlockSpin->setMinimumWidth(150);
    maxLogBlockSpin->setRange(100, 500000);
    maxLogBlockSpin->setSingleStep(1000);
    maxLogBlockSpin->setValue(AppSettings::getMaxLogBlockCount());
    QPushButton *resetMaxLogBtn = nullptr;
    auto maxLogRow = createSettingsLine(maxLogBlockSpin, &resetMaxLogBtn);
    formLayout->addRow(tr("Макс. количество строк:"), maxLogRow);

    connect(resetMaxLogBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearMaxLogBlockCount();
        maxLogBlockSpin->setValue(AppSettings::getMaxLogBlockCount());
    });

    static int lastValue = AppSettings::getMaxLogBlockCount();
    connect(maxLogBlockSpin, &QSpinBox::valueChanged, this, [this](int value){
        maxLogBlockSpin->blockSignals(true);

        if (lastValue == 1000){
            if (value > 1000){
                maxLogBlockSpin->setSingleStep(1000);
                maxLogBlockSpin->setValue(2000);
            }else{
                maxLogBlockSpin->setSingleStep(100);
                maxLogBlockSpin->setValue(900);
            }
        }
        lastValue = maxLogBlockSpin->value();
        maxLogBlockSpin->blockSignals(false);
    });


    layout->addLayout(formLayout);
    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::createLanguageSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Настройки языка</h3>"), page));

    auto *formLayout = new QFormLayout();
    formLayout->setContentsMargins(0, 5, 0, 5);
    formLayout->setSpacing(8);
    formLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    languageCombo = new QComboBox(page);
    languageCombo->setMinimumWidth(200);

    QString sysLangCode = QLocale::system().name().left(2);
    QString sysLangText = (sysLangCode == QStringLiteral("ru")) ? tr("Русский") : tr("English");

    languageCombo->addItem(tr("По умолчанию (%1)").arg(sysLangText), QStringLiteral("system"));
    languageCombo->addItem(tr("Русский (Russian)"), QStringLiteral("ru"));
    languageCombo->addItem(tr("English"), QStringLiteral("en"));
#ifdef QT_DEBUG
    languageCombo->addItem(tr("Оригинальный текст (только Debug)"), QStringLiteral("none"));
#endif

    QString currentLang = AppSettings::getAppLanguage();
    int targetIdx = languageCombo->findData(currentLang);
    if (targetIdx != -1) {
        languageCombo->setCurrentIndex(targetIdx);
    }

    QPushButton *resetLangBtn = nullptr;
    auto langRow = createSettingsLine(languageCombo, &resetLangBtn);
    formLayout->addRow(tr("Язык интерфейса:"), langRow);

    connect(resetLangBtn, &QPushButton::clicked, this, [this](){
        AppSettings::clearAppLanguage();
        int idx = languageCombo->findData(AppSettings::getAppLanguage());
        if (idx != -1) languageCombo->setCurrentIndex(idx);
    });

    layout->addLayout(formLayout);

    auto *warningLabel = new QLabel(tr("<i>* Изменения вступят в силу после перезапуска приложения.</i>"), page);
    warningLabel->setStyleSheet("color: #6c757d;");
    layout->addWidget(warningLabel);

    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::createRtuSettings()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(new QLabel(tr("<h3>Настройки режима Modbus RTU</h3>"), page));

    auto *formLayout = new QFormLayout();
    formLayout->setContentsMargins(0, 5, 0, 5);
    formLayout->setSpacing(8);
    formLayout->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

    auto *btnOpenRtuDialog = new QPushButton(tr("Настроить..."), page);
    btnOpenRtuDialog->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    QPushButton *resetRtuBtn = nullptr;
    QLabel *rtuStatusLabel = nullptr;
    auto rtuRow = createSettingsLine(btnOpenRtuDialog, &resetRtuBtn, &rtuStatusLabel);
    updateRtuStatusLabel(rtuStatusLabel);
    formLayout->addRow(tr("Параметры RS-485:"), rtuRow);

    connect(btnOpenRtuDialog, &QPushButton::clicked, this, [this, rtuStatusLabel]() {
        RtuSettingsDialog dlg(this);
        if (dlg.exec() == QDialog::Accepted) {
            plcManager::instanse()->reloadRtuProfiles();
            updateRtuStatusLabel(rtuStatusLabel);
        }
    });

    connect(resetRtuBtn, &QPushButton::clicked, this, [this, rtuStatusLabel]() {
        AppSettings::clearRtuProfiles();
        plcManager::instanse()->reloadRtuProfiles();
        updateRtuStatusLabel(rtuStatusLabel);
    });

    layout->addLayout(formLayout);
    layout->addStretch();
    return page;
}

void SettingsDialog::updateRepoStatusLabel(QLabel *label)
{
    if (!label) return;

    QString currentPath = AppSettings::firmwareRepositoryRoot();
    if (currentPath.isEmpty()) {
        label->setText(tr("<i>Репозиторий не настроен</i>"));
        label->setToolTip(QString());
    } else {
        label->setText(tr("Текущий путь: %1").arg(QDir::toNativeSeparators(currentPath)));
    }
}

void SettingsDialog::updateRtuStatusLabel(QLabel *label)
{
    if (!label) return;

    const auto profiles = AppSettings::getRtuProfiles();
    QStringList formatted;
    formatted.reserve(profiles.size());
    for (const auto &cfg : profiles) {
        formatted << DiscoverDockWidget::formatRtuProfile(cfg);
    }

    label->setText(tr("Количество профилей: %1").arg(profiles.size()));
    label->setToolTip(formatted.join('\n'));
}

#include <QPixmap>
#include <QPainter>

void SettingsDialog::populateColorComboBox(QComboBox *combo, int currentSelectedColor, const QList<ColorItem> &colors)
{
    if (!combo) return;

    for (const auto &item : colors) {
        // Создаем маленькую квадратную иконку 16x16
        QPixmap pixmap(16, 16);
        pixmap.fill(item.color);

        // Отрисовка черной рамки
        QPainter painter(&pixmap);
        painter.setPen(Qt::black);
        painter.drawRect(0, 0, 15, 15);
        painter.end();

        combo->addItem(QIcon(pixmap), item.name, static_cast<int>(item.color));
    }

    // Выставляем текущий сохраненный цвет
    int targetIndex = combo->findData(currentSelectedColor);
    if (targetIndex != -1) {
        combo->setCurrentIndex(targetIndex);
    }
}


QWidget *SettingsDialog::createSettingsLine(QWidget *mainWidget, QPushButton **outResetButton, QLabel **outStatusLabel)
{
    auto *container = new QWidget(this);
    auto *hLayout = new QHBoxLayout(container);
    hLayout->setContentsMargins(0, 0, 0, 0);
    hLayout->setSpacing(8);

    hLayout->addWidget(mainWidget);

    if (outResetButton) {
        auto *resetBtn = new QPushButton(tr("Сбросить..."), container);
        resetBtn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        hLayout->addWidget(resetBtn);
        *outResetButton = resetBtn;
    }

    if (outStatusLabel) {
        auto *statusLabel = new QLabel(container);
        hLayout->addWidget(statusLabel);
        *outStatusLabel = statusLabel;
    }
    hLayout->addStretch();
    return container;
}
