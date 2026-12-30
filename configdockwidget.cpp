#include "configdockwidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFile>
#include <QFileInfo>
#include <QTableView>
#include <QHeaderView>
#include <QEvent>
#include <QMouseEvent>
#include <QScrollBar>
#include <QFrame>
#include <QIcon>
#include <QMenu>
#include <QToolButton>
#include <QActionGroup>
#include <QMessageBox>
#include <QStandardPaths>
#include "logmanager.h"
#include "mainwindow.h"
#include "watchdockwidget.h"
#include "appsettings.h"


ConfigDockWidget::ConfigDockWidget(const QString &name, MainWindow *parent)
    : DocumentDockWidget(QString(tr("Конфигурация: %1")).arg(name), parent),
    lbplc(plcManager::instanse()),
    p_mainWindow(parent)
{
    setDocumentName(name);
    QWidget *content = new QWidget(this);
    setWidget(content);

    // Основной вертикальный макет виджета
    QVBoxLayout* mainLayout = new QVBoxLayout(content);
    mainLayout->setSpacing(5);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    // QVBoxLayout* layout = new QVBoxLayout(content);
    // layout->setSpacing(0);  // Расстояние МЕЖДУ topLayout и QTextEdit (минимальное)

    // 1. Оставляем верхнюю панель управления
    QHBoxLayout* topLayout = new QHBoxLayout();
    configButton = new QPushButton(tr("Сконфигурировать"), this);
    configButton->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    topLayout->addWidget(configButton,1);

    plcSelector = new QComboBox(this);
    plcSelector->setPlaceholderText(tr("Выберите ПЛК...")); // Подсказка, если список пуст
    QTableView* tableView = new QTableView(this);
    tableView->setSelectionBehavior(QAbstractItemView::SelectRows); // Выделять всю строку целиком
    tableView->setSelectionMode(QAbstractItemView::SingleSelection); // Только один ПЛК за раз
    tableView->setShowGrid(false); // Отключаем сетку для более чистого вида
    tableView->verticalHeader()->hide(); // Прячем левую нумерацию строк
    // Настраиваем поведение колонок, чтобы они занимали всё доступное место
    tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tableView->verticalHeader()->setDefaultSectionSize(20); // Задаем высоту строк такую же, как и у QComboBox (20px)
    tableView->horizontalHeader()->hide(); // Прячем верхние заголовки, если они не нужны
    plcSelector->setView(tableView); // Устанавливаем таблицу как выпадающий виджет
    topLayout->addWidget(plcSelector,3);
    topLayout->addStretch(3);
    mainLayout->addLayout(topLayout);
    plcSelector->installEventFilter(this);

    // 2. Создаем горизонтальный макет для бокового меню и контента
    QHBoxLayout* contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(2);
    contentLayout->setContentsMargins(0, 0, 0, 0);

    // 3. Инициализируем боковую панель навигации (QListWidget)
    sidebarMenu = new QListWidget(this);
    sidebarMenu->setFixedWidth(120); // Фиксированная компактная ширина для текста
    sidebarMenu->setSpacing(4);

    sidebarMenu->setStyleSheet(
        "QListWidget {"
        "   border: none;"
        "   background-color: #f5f5f5;" // Легкий серый фон панели
        "   outline: 0;"
        "}"
        "QListWidget::item {"
        "   padding: 8px 6px;"
        "   border-radius: 4px;"
        "   color: #333333;"
        "}"
        "QListWidget::item:selected {"
        "   background-color: #0078d7;" // Синий акцент активной вкладки
        "   color: white;"
        "}"
        "QListWidget::item:hover:!selected {"
        "   background-color: #e5e5e5;"
        "}"
        );

    sidebarMenu->addItem(new QListWidgetItem(tr("Text View")));
    sidebarMenu->addItem(new QListWidgetItem(tr("Var View")));
    sidebarMenu->addItem(new QListWidgetItem(tr("IO View")));

    // 4. Инициализируем стек-контейнер для страниц
    stackedContainer = new QStackedWidget(this);

    // Страница 0: Текстовый редактор YAML
    yamlPage = new yamlTextView(this);
    stackedContainer->addWidget(yamlPage); // Индекс 0 в стеке

    // Страница 1: Просмотр переменных (VarView)
    varPage = new varView(this);
    stackedContainer->addWidget(varPage); // Индекс 1 в стеке

    // Страница 2: Настройка модулей ПЛК (DeviceView - задел на будущее)
    devicePage = new deviceView(this);
    stackedContainer->addWidget(devicePage); // Индекс 2 в стеке

    // 5. Собираем макет контента
    QWidget *sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setStyleSheet(
        "QWidget#sidebar {"
        "   background-color: #f5f5f5;"
        "}"
        "QWidget#sidebar QPushButton, QWidget#sidebar QToolButton {"
        "   border: none;"
        "   border-radius: 4px;"
        "   padding: 8px 6px;"
        "   text-align: left;"
        "   color: #333333;"
        "   background-color: transparent;"
        "}"
        "QWidget#sidebar QPushButton:hover, QWidget#sidebar QToolButton:hover {"
        "   background-color: #e5e5e5;"
        "}"
        "QWidget#sidebar QPushButton:pressed, QWidget#sidebar QToolButton:pressed {"
        "   background-color: #0078d7;"
        "   color: white;"
        "}"
        "QWidget#sidebar QToolButton {"
        "   padding-right: 22px;"
        "}"
        "QWidget#sidebar QToolButton::menu-indicator {"
        "   image: url(:/icons/arrow_right.svg);"
        "   subcontrol-origin: padding;"
        "   subcontrol-position: center right;"
        "   right: 8px;"
        "   width: 8px;"
        "   height: 12px;"
        "}"
        );
    QVBoxLayout *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->setSpacing(4);
    sidebarLayout->addWidget(sidebarMenu, 1);

    auto *separator = new QFrame(sidebar);
    separator->setFixedHeight(1);
    separator->setStyleSheet("background-color: #d0d0d0;");
    sidebarLayout->addWidget(separator);

    programMenu = new QMenu(this);
    programMenu->setToolTipsVisible(true);
    progButton = new QToolButton(sidebar);
    progButton->setIcon(QIcon(QStringLiteral(":/icons/select_prog.svg")));
    progButton->setIconSize(QSize(20, 20));
    progButton->setText(tr("Prog"));
    progButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    progButton->setPopupMode(QToolButton::InstantPopup);
    progButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    progButton->setMenu(programMenu);
    progButton->setToolTip(tr("Выбрать программу"));

    buildButton = new QPushButton(QIcon(QStringLiteral(":/icons/build.svg")),
                                  tr("Build"), sidebar);
    buildButton->setIconSize(QSize(20, 20));
    buildButton->setToolTip(tr("Собрать программу"));
    buildAllButton = new QPushButton(QIcon(QStringLiteral(":/icons/build_all.svg")),
                                     tr("Build all"), sidebar);
    buildAllButton->setIconSize(QSize(20, 20));
    buildAllButton->setToolTip(tr("Собрать все программы"));
    uploadButton = new QPushButton(QIcon(QStringLiteral(":/icons/upload.svg")),
                                   tr("Upload"), sidebar);
    uploadButton->setIconSize(QSize(20, 20));
    uploadButton->setToolTip(tr("Загрузить программу"));
    uploadAllButton = new QPushButton(QIcon(QStringLiteral(":/icons/upload_all.svg")),
                                      tr("Upload all"), sidebar);
    uploadAllButton->setIconSize(QSize(20, 20));
    uploadAllButton->setToolTip(tr("Загрузить все программы"));

    sidebarLayout->addWidget(progButton);
    sidebarLayout->addWidget(buildButton);
    sidebarLayout->addWidget(buildAllButton);
    sidebarLayout->addWidget(uploadButton);
    sidebarLayout->addWidget(uploadAllButton);

    contentLayout->addWidget(sidebar);
    contentLayout->addWidget(stackedContainer, 1); // Растягиваем контентную область
    mainLayout->addLayout(contentLayout);

    // 6. Подключение сигналов и слотов переключения страниц
    connect(sidebarMenu, &QListWidget::currentRowChanged,
            this, &ConfigDockWidget::onSidebarRowChanged);

    connect(yamlPage, &yamlTextView::TextChanged, this, &ConfigDockWidget::onTextChanged);
    // editor->setContextMenuPolicy(Qt::CustomContextMenu);
    // connect(editor, &QTextEdit::customContextMenuRequested, this, &ConfigDockWidget::showCustomContextMenu);

    connect(configButton, &QPushButton::clicked, this, &ConfigDockWidget::onConfigureClicked);

    connect(programMenu, &QMenu::aboutToShow, this, [this]() {
        refreshPrograms();
    });
    connect(buildButton, &QPushButton::clicked, this, [this]() {
        if (!lbplc)
            return;
        if (selectedProg < 0) {
            QMessageBox::warning(this, tr("Внимание"), tr("Программа не выбрана."));
            return;
        }
        if (!ensureConfigurationSavedForProgramOperation())
            return;
        debugApp() << "Build button pressed" << QStringLiteral("prg%1").arg(selectedProg);
        lbplc->startBuild(makeProgramRequest(selectedProg));
    });
    connect(buildAllButton, &QPushButton::clicked, this, [this]() {
        if (!lbplc)
            return;
        if (!ensureConfigurationSavedForProgramOperation())
            return;
        debugApp() << "BuildAll button pressed";
        lbplc->startBuildAll(makeProgramRequest(-1));
    });
    connect(uploadButton, &QPushButton::clicked, this, [this]() {
        if (!lbplc)
            return;
        if (selectedProg < 0) {
            QMessageBox::warning(this, tr("Внимание"), tr("Программа не выбрана."));
            return;
        }
        if (!ensureConfigurationSavedForProgramOperation())
            return;
        const plc::CommandContext ctx = getCtxFromSelector();
        if (ctx.ipv6.isNull()) {
            QMessageBox::warning(this, tr("Внимание"),
                                 tr("Не удалось определить адрес выбранного ПЛК."));
            return;
        }
        debugApp() << "Upload button pressed" << QStringLiteral("prg%1").arg(selectedProg);
        lbplc->startUpload(ctx, makeProgramRequest(selectedProg));
    });
    connect(uploadAllButton, &QPushButton::clicked, this, [this]() {
        if (!lbplc)
            return;
        if (!ensureConfigurationSavedForProgramOperation())
            return;
        const plc::CommandContext ctx = getCtxFromSelector();
        if (ctx.ipv6.isNull()) {
            QMessageBox::warning(this, tr("Внимание"),
                                 tr("Не удалось определить адрес выбранного ПЛК."));
            return;
        }
        debugApp() << "UploadAll button pressed";
        lbplc->startUploadAll(ctx, makeProgramRequest(-1));
    });

    if (lbplc) {
        connect(lbplc, &plcManager::programOperationStarted, this,
                [this](plcManager::ProgramOperation) { updateProgramButtons(); });
        connect(lbplc, &plcManager::programOperationFinished, this,
                [this](plcManager::ProgramOperation, int) { updateProgramButtons(); });
    }

    connect(plcSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ConfigDockWidget::scrollToSelectedPlc);

    confAction = new QAction(QString(tr("Сконфигурировать %1"))
                                 .arg(documentName()), this);
    connect(confAction, &QAction::triggered, this, [this](){
        onConfigureClicked();
    });
    // CommandManager::instance()->setConfAction(confAction);

    connect(varPage, &varView::onChanged, this, [this]{
        setModified(true);
        updateTitle();
    });

    connect(devicePage, &deviceView::onChanged, this, [this]{
        setModified(true);
        updateTitle();
    });

    connect(varPage, &varView::addVariableToWatch,
            this, &ConfigDockWidget::onAddVariableToWatch);

    connect(yamlPage, &yamlTextView::isReplaceComplete, varPage, &varView::resetModified);
    connect(yamlPage, &yamlTextView::isReplaceComplete, devicePage, &deviceView::resetModified);

    // Устанавливаем дефолтную страницу (YAML) при запуске
    sidebarMenu->setCurrentRow(0);
    yamlParser = new lbyaml(QString(), lbyaml::data, this);
    refreshPrograms();
}

void ConfigDockWidget::setConfig(const QString &yaml)
{
    if (yamlParser)
        yamlParser->deleteLater();
    yamlParser = new lbyaml(yaml, lbyaml::data, this);

    originalYaml = yaml;
    yamlPage->setText(originalYaml);
    // editor->blockSignals(true);
    // editor->setPlainText(yaml);
    // editor->blockSignals(false);
    setModified(false);
    plcSelector->blockSignals(true);
    plcSelector->clear();

    // Используем новый метод для генерации модели
    plcSelector->setModel(createPlcModel(yaml));
    plcSelector->setModelColumn(0);

    setDocumentName(plcSelector->currentText());
    yamlParser->setlbhost(documentName());
    // plcSelector->setCurrentIndex(-1); // Показываем подсказку при открытии нового файла
    plcSelector->blockSignals(false);

    updateTasks();
    refreshPrograms();
}

// QString ConfigDockWidget::config() const
// {
//     return yamlPage->getEditor()->toPlainText();
// }

bool ConfigDockWidget::openFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }
    QTextStream in(&file);
    setConfig(in.readAll());
    setCurrentFilePath(filePath);
    if (yamlParser)
        yamlParser->deleteLater();
    yamlParser = new lbyaml(filePath, lbyaml::file, this);
    yamlParser->setlbhost(documentName());
    updateTitle();
    updateTasks();
    refreshPrograms();
    return true;
}

bool ConfigDockWidget::prepareForSave()
{
    return isModifiedPages(true) != QMessageBox::Cancel;
}

QString ConfigDockWidget::saveDialogTitle() const
{
    return tr("Сохранить конфигурацию как...");
}

QString ConfigDockWidget::saveDialogFilter() const
{
    return tr("YAML Files (*.yaml *.yml);;All Files (*)");
}

QString ConfigDockWidget::saveDialogStartPath() const
{
    return displayName();
}

QString ConfigDockWidget::documentText() const
{
    return yamlPage->text();
}

void ConfigDockWidget::onDocumentSaved(const QString &filePath, const QString &text)
{
    Q_UNUSED(filePath);
    originalYaml = text; // Сбрасываем флаг модификации
    updateTitle();
}

void ConfigDockWidget::onTextChanged()
{
    setModified(yamlPage->text() != originalYaml);
    updateTitle();
}


void ConfigDockWidget::onConfigureClicked()
{
    int result = isModifiedPages(true);

    if (result == QMessageBox::Cancel) {
        return;
    }
    QString currentSelected = plcSelector->currentText();
    plcSelector->blockSignals(true);
    plcSelector->clear();

    // Передаем актуальный текст из редактора в наш метод
    plcSelector->setModel(createPlcModel(yamlPage->text()));
    plcSelector->setModelColumn(0);

    // Восстанавливаем позицию
    int index = plcSelector->findText(currentSelected);
    plcSelector->setCurrentIndex(index); // Если index == -1, Qt сам покажет placeholder

    // int currentRow = plcSelector->currentIndex();
    if (index < 0) {
        QMessageBox::warning(this,
                             tr("Внимание"),
                             tr("Не выбрана конфигурация"));
        return;
    }
    // QString selectedPlc = plcSelector->currentText();
    QStandardItemModel* model = qobject_cast<QStandardItemModel*>(plcSelector->model());
    QString mac;
    if (model) {
        mac = model->item(index, 1)->text();
        debugApp() << tr("Запуск конфигурации для:") << currentSelected << tr("с MAC-адресом:") << mac;
    }

    if (isModified() || getCurrentFilePath().isEmpty()){
        QMessageBox msgBox(QMessageBox::Question,
                           tr("Внимание"),
                           tr("Конфигурация была изменена или не сохранена.\n"
                           "Сохранить и сконфигурировать?"),
                           QMessageBox::Ok | QMessageBox::Cancel,
                           this);
        // Запускаем в синхронном режиме и получаем результат
        int result = msgBox.exec();
        if (result == QMessageBox::Ok) {
            // Код для сохранения файла
            if (!saveFile())
                return;
        } else if (result == QMessageBox::Cancel) {
            // Код для отмены действия
            return;
        }
    }
    plc::CommandContext ctx;
    // ctx.name = currentSelected;
    // ctx.ipv6 = QHostAddress(lbyaml::MacToIPv6(mac));
    if (lbplc)
        lbplc->startConf(lbplc->getctx(lbyaml::MacToIPv6(mac), currentSelected), getCurrentFilePath());
}

QList<QAction *> ConfigDockWidget::textActions() const
{
    if (yamlPage) {
        return yamlPage->textActions();
    }
    return QList<QAction*>();
}

void ConfigDockWidget::scrollToSelectedPlc(int index)
{
    if (index < 0) return;
    yamlParser->setlbhost(plcSelector->currentText());
    setDocumentName(plcSelector->currentText());
    updateTasks();
    refreshPrograms();
    switch (sidebarMenu->currentRow()) {
    case 0:{
        QStandardItemModel* model = qobject_cast<QStandardItemModel*>(plcSelector->model());
        if (!model) return;
        QVariant lineData = model->item(index, 0)->data(Qt::UserRole);
        if (!lineData.isValid()) return;
        int targetLine = lineData.toInt();
        yamlPage->scrollToLine(targetLine);
    }
    break;
    case 1:
        varPage->updateData(yamlParser);
    break;
    case 2:
        devicePage->updateData(yamlParser);
    break;
    default:
        break;
    }
}

bool ConfigDockWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == plcSelector) {
        if (event->type() == QEvent::MouseButtonPress &&
            static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            QString currentSelected = plcSelector->currentText();

            plcSelector->blockSignals(true);
            plcSelector->clear();

            // Передаем актуальный текст из редактора в наш метод
            plcSelector->setModel(createPlcModel(yamlPage->text()));
            plcSelector->setModelColumn(0);

            // Восстанавливаем позицию
            int index = plcSelector->findText(currentSelected);
            plcSelector->setCurrentIndex(index); // Если index == -1, Qt сам покажет placeholder

            plcSelector->blockSignals(false);
        }
    }

    return QDockWidget::eventFilter(watched, event);
}

void ConfigDockWidget::closeEvent(QCloseEvent *event)
{
    // 1. Сначала синхронизируем вкладки Var View и IO View.
    // Если пользователь нажал Cancel в этом диалоге, отменяем закрытие.
    if (isModifiedPages(true) == QMessageBox::Cancel) {
        event->ignore(); // Не закрывать док
        return;
    }

    // 2. Теперь проверяем, изменена ли конфигурация (или была изменена через вкладки)
    DocumentDockWidget::closeEvent(event);
}

QString ConfigDockWidget::closeDialogTitle() const
{
    return tr("Закрытие конфигурации");
}

QString ConfigDockWidget::closeDialogText() const
{
    return tr("Конфигурация \"%1\" была изменена.").arg(displayName());
}


QString ConfigDockWidget::getPlcName() const
{
    return documentName();
}

void ConfigDockWidget::updateTitle()
{
    QString prefix = isModified() ? "* " : "";
    setWindowTitle(QString(tr("%1Конфигурация: %2")).arg(prefix, documentName()));
}

QStandardItemModel *ConfigDockWidget::createPlcModel(const QString &yamlText)
{
    yamlParser->setConfig(yamlPage->text(), lbyaml::data);
    QMultiMap<QString, lbyaml::lbhost> mmap = yamlParser->getallhostline();
    // lbyaml *y = new lbyaml(yamlText, lbyaml::data);
    // QMultiMap<QString, lbyaml::lbhost> mmap = y->getallhostline();
    // y->deleteLater();

    QStandardItemModel* model = new QStandardItemModel(mmap.size(), 2, this);
    int row = 0;
    for (auto it = mmap.constBegin(); it != mmap.constEnd(); ++it) {
        // Колонка 0: Имя ПЛК
        QStandardItem* nameItem = new QStandardItem(it.key());
        nameItem->setData(it.value().line, Qt::UserRole);
        model->setItem(row, 0, nameItem);

        // Колонка 1: MAC-адрес
        QStandardItem* macItem = new QStandardItem(it.value().mac);
        macItem->setForeground(QBrush(Qt::gray)); // Сохраняем ваш серый цвет для MAC
        model->setItem(row, 1, macItem);

        row++;
    }
    return model;
}

void ConfigDockWidget::onSidebarRowChanged(int index)
{
    if (index < 0 || !stackedContainer) return;

    // Переключаем видимый виджет в контейнере
    stackedContainer->setCurrentIndex(index);

    // Логика синхронизации данных между представлениями
    if (index == 1) {
        isModifiedPages();
        yamlParser->setConfig(yamlPage->text(), lbyaml::data);
        if (varPage)
            varPage->updateData(yamlParser);
    }
    else if (index == 2) {
        // Пользователь перешел во вкладку "Модули I/O" (DeviceView)
        // Аналогично парсим YAML под нужды конфигуратора модулей
        isModifiedPages();
        yamlParser->setConfig(yamlPage->text(), lbyaml::data);
        if (devicePage)
            devicePage->updateData(yamlParser);
    }
    else if (index == 0) {
        isModifiedPages();
        scrollToSelectedPlc(plcSelector->currentIndex());
    }
}

void ConfigDockWidget::onAddVariableToWatch(const QString &varName)
{
    QString currentPlc = plcSelector->currentText();
    if (currentPlc.isEmpty()) {
        QMessageBox::warning(this,
                             tr("Внимание"),
                             tr("Не выбрана конфигурация"));
        return;
    }
    int index = plcSelector->findText(currentPlc);
    QStandardItemModel* model = qobject_cast<QStandardItemModel*>(plcSelector->model());
    QString ipv6 = QHostAddress(lbyaml::MacToIPv6(model->item(index, 1)->text())).toString();
    auto watches = p_mainWindow->getWatchDocks();
    WatchDockWidget* watch = nullptr;
    if (!watches.isEmpty())
    {
        for (auto w : std::as_const(watches)) {
            if (w->getPlcName() == currentPlc){
                watch = w;
                break;
            }
        }
    }
    if (!watch){
        debugApp() << "onAddVariableToWatch: New Watch" << ipv6 << documentName() << varName;
        // plc::CommandContext ctx;
        // ctx.ipv6 = QHostAddress(ipv6);
        // ctx.ipv6.setScopeId(plcManager::instanse()->getIf(ipv6));
        // ctx.name = documentName();
        watch = p_mainWindow->createWatchDockWidget(lbplc->getctx(ipv6, documentName()));
        watch->addVar(varName);
        watch->toggleConnection();
    }else{
        debugApp() << "onAddVariableToWatch:" << ipv6 << documentName() << varName;
        watch->addVar(varName);
        if (!plcManager::instanse()->activeWatchKeys().contains(currentPlc))
            watch->toggleConnection();
    }
    watch->show();
    watch->raise();
}

bool ConfigDockWidget::replacePlcBlockInYaml(const QString &newPlcBlockText)
{
    if (!yamlParser)
        yamlParser = new lbyaml(QString(), lbyaml::data, this);
    QMap<int, QStringList> plcLineMap;
    QMultiMap<QString, lbyaml::lbhost> mmap = yamlParser->getallhostline();

    for (auto it = mmap.constBegin(); it != mmap.constEnd(); ++it) {
        QStringList plcInfo;
        plcInfo << it.key() << it.value().mac;
        plcLineMap.insert(it.value().line, plcInfo);
    }

    QString currentMac;
    QStandardItemModel* comboModel = qobject_cast<QStandardItemModel*>(plcSelector->model());
    int comboIndex = plcSelector->currentIndex();
    if (comboModel && comboIndex >= 0) {
        currentMac = comboModel->item(comboIndex, 1)->text();
    }

    auto targetIt = plcLineMap.end();
    for (auto it = plcLineMap.begin(); it != plcLineMap.end(); ++it) {
        if (it.value().at(0) == documentName() && it.value().at(1) == currentMac) {
            targetIt = it;
            break;
        }
    }

    int startLine = 0;
    int endLine = 0;

    if (targetIt == plcLineMap.end()) {
        auto reply = QMessageBox::question(this, tr("Конфигурация не найдена"),
                                           QString(tr("ПЛК %1 (MAC: %2) не найден в файле.\n"
                                                    "Хотите создать для него новую конфигурацию в начале файла?"))
                                               .arg(documentName(), currentMac),
                                           QMessageBox::Yes | QMessageBox::No);

        if (reply != QMessageBox::Yes) {
            return false;
        }

        startLine = 0;
        endLine = 0;
    }
    else {
        startLine = targetIt.key();
        auto nextIt = std::next(targetIt);

        if (nextIt != plcLineMap.end()) {
            endLine = nextIt.key() - 1;
        } else {
            endLine = -1;
        }
    }

    const QString oldYamlText = yamlPage->text();

    yamlPage->replacePlcBlock(
        startLine,
        endLine,
        newPlcBlockText
    );

    const QString candidateYamlText = yamlPage->text();

    try {
        yamlParser->setConfig(
            candidateYamlText,
            lbyaml::data
        );
    }
    catch (...) {
        debugApp() << "replacePlcBlockInYaml: invalid YAML, rollback";

// #ifndef NDEBUG
//         // Keep the failed candidate only in debug builds and outside the
//         // working directory. Production builds must not leave a copy of PLC
//         // configuration next to the executable/project.
//         const QString debugPath =
//             QStandardPaths::writableLocation(QStandardPaths::TempLocation)
//             + "/lbcfg-sync-candidate.yaml";
//         QFile debugFile(debugPath);
//         if (debugFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
//             QTextStream out(&debugFile);
//             out << candidateYamlText;
//             debugFile.close();
//             debugApp() << "Invalid YAML candidate saved to" << debugPath;
//         }
// #endif

        // Возвращаем пользователю заведомо валидный исходный текст.
        yamlPage->setText(oldYamlText);

        // И возвращаем parser в согласованное состояние.
        yamlParser->setConfig(
            oldYamlText,
            lbyaml::data
        );

        throw;
    }

    return true;
}

int ConfigDockWidget::isModifiedPages(bool allowCancel)
{
    // Проверяем, есть ли вообще изменения во вкладках
    bool hasChanges = varPage->isModified() || devicePage->isModified();
    if (!hasChanges) {
        return QMessageBox::No; // Изменений нет, можно продолжать стандартный флоу
    }

    // Настраиваем конфигурацию кнопок в зависимости от контекста
    QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No;
    if (allowCancel) {
        buttons |= QMessageBox::Cancel;
    }

    // Показываем диалог
    QMessageBox::StandardButton reply = QMessageBox::question(
        this, tr("Изменение конфигурации"),
        tr("Данные в визуальных вкладках были изменены.\n"
        "Пользовательские комментарии будут удалены.\n"
        "Обновить исходный YAML?"),
        buttons
        );

    // Если пользователь нажал Cancel или No, изменения в YAML не вносятся
    if (reply == QMessageBox::Cancel || reply == QMessageBox::No) {
        return reply;
    }

    try {
        debugApp() << "SYNC: begin";
        if (varPage->isModified()){
            debugApp() << "SYNC: getUpdatedData";
            auto updatedData = varPage->getUpdatedData();
            debugApp() << "SYNC: implementLbVarMap";
            yamlParser->implementLbVarMap(updatedData);
            debugApp() << "SYNC: getFormattedYaml";
            QString plcYamlText = yamlParser->getFormattedYaml(lbyaml::retainY);
            debugApp() << "SYNC: formatted YAML size" << plcYamlText.size();
            debugApp() << "SYNC: replacePlcBlockInYaml";
            if (!replacePlcBlockInYaml(plcYamlText)) {
                debugApp() << "SYNC: replacePlcBlockInYaml returned false";
                QMessageBox::critical(
                    this,
                    tr("Ошибка синхронизации"),
                    tr("Не удалось заменить блок ПЛК в YAML.")
                );
                return QMessageBox::No;
            }
            debugApp() << "SYNC: Var View completed";
        }
        else if (devicePage->isModified()){
            debugApp() << "SYNC: devicePage getUpdateData";
            // Забираем измененную структуру в виде JSON
            QJsonObject updatedJson = devicePage->getUpdateData();
            debugApp() << "SYNC: devicePage getlbconf";
            // Генерируем текст измененного блока модулей ПЛК
            QString updatedYamlText = yamlParser->getlbconf(updatedJson,
                                                            lbyaml::raw,
                                                            AppSettings::getMaxFlowLevel(),
                                                            static_cast<YAML::EmitterStyle::value>(AppSettings::getStyleYamlArray()));
            debugApp() << "SYNC: devicePage replacePlcBlockInYaml";
            if (!replacePlcBlockInYaml(updatedYamlText)) {
                QMessageBox::critical(
                    this,
                    tr("Ошибка синхронизации"),
                    tr("Не удалось заменить блок ПЛК в YAML.")
                );

                return QMessageBox::No;
            }
            debugApp() << "SYNC: IO View completed";
        }
        debugApp() << "SYNC: end";
    }
    catch (const std::exception &e) {
        QString errorText =
            QString(tr("Ошибка преобразования конфигурации: %1"))
                .arg(QString::fromUtf8(e.what()));

        debugApp() << "SYNC EXCEPTION:" << errorText;

        QMessageBox::critical(
            this,
            tr("Ошибка синхронизации YAML"),
            errorText
        );

        return QMessageBox::No;
    }
    catch (...) {
        debugApp() << "SYNC: unknown exception";

        QMessageBox::critical(
            this,
            tr("Ошибка синхронизации YAML"),
            tr("Возникло неизвестное исключение при обновлении YAML.")
        );

        return QMessageBox::No;
    }
    return reply;
}

void ConfigDockWidget::updateTasks()
{
    if (!yamlParser)
        return;

    const QMap<quint32, QList<lbyaml::tasks>> tasks = yamlParser->getTasks();
    const plc::CommandContext ctx = getCtxFromSelector();
    if (ctx.ipv6.isNull())
        return;

    emit isTasksRecived(ctx, tasks);
}

QList<ConfigDockWidget::ProgramInfo> ConfigDockWidget::collectPrograms() const
{
    QList<ProgramInfo> result;
    if (!yamlPage || !plcSelector)
        return result;

    const QString host = plcSelector->currentText();
    if (host.isEmpty())
        return result;

    lbyaml yaml(yamlPage->text(), lbyaml::data);
    yaml.setlbhost(host);

    const QMap<quint32, QList<lbyaml::tasks>> tasks = yaml.getTasks();
    QMap<int, ProgramInfo> byNumber;
    for (auto it = tasks.cbegin(); it != tasks.cend(); ++it) {
        const QString taskName = (it.key() == lbyaml::OnStopTaskKey)
            ? QStringLiteral("on_stop")
            : QStringLiteral("task%1").arg(it.key());
        for (const lbyaml::tasks &task : it.value()) {
            const int num = static_cast<int>(task.prg.num);
            auto found = byNumber.find(num);
            if (found == byNumber.end()) {
                ProgramInfo info;
                info.number = num;
                info.enabled = task.prg.enable;
                info.file = task.prg.file;
                info.tasks.append(taskName);
                byNumber.insert(num, info);
            } else {
                found->enabled = found->enabled || task.prg.enable;
                if (found->file.isEmpty())
                    found->file = task.prg.file;
                if (!found->tasks.contains(taskName))
                    found->tasks.append(taskName);
            }
        }
    }
    return byNumber.values();
}

void ConfigDockWidget::refreshPrograms()
{
    if (!yamlPage || !plcSelector || !buildButton || !uploadButton)
        return;

    const QList<ProgramInfo> programs = collectPrograms();
    m_hasPrograms = !programs.isEmpty();
    updateProgramButtons();

    bool stillAvailable = false;
    for (const ProgramInfo &p : programs) {
        if (p.number == selectedProg) {
            stillAvailable = true;
            break;
        }
    }

    if (!stillAvailable) {
        selectedProg = -1;
        for (const ProgramInfo &p : programs) {
            if (p.enabled) {
                selectedProg = p.number;
                break;
            }
        }
        if (selectedProg < 0 && !programs.isEmpty())
            selectedProg = programs.first().number;
    }

    updateProgramLabels();
    rebuildProgramMenu(programs);
}

void ConfigDockWidget::rebuildProgramMenu(const QList<ProgramInfo> &programs)
{
    if (!programMenu)
        return;

    programMenu->clear();
    if (programActionGroup) {
        programActionGroup->deleteLater();
        programActionGroup = nullptr;
    }
    programActionGroup = new QActionGroup(programMenu);
    programActionGroup->setExclusive(true);

    if (programs.isEmpty()) {
        QAction *empty = programMenu->addAction(tr("Программы не найдены"));
        empty->setEnabled(false);
        return;
    }

    for (const ProgramInfo &p : programs) {
        QString label = QStringLiteral("prg%1").arg(p.number);
        if (!p.file.isEmpty())
            label += QStringLiteral(" — ") + QFileInfo(p.file).fileName();
        if (!p.enabled)
            label += QStringLiteral(" ") + tr("(disabled)");

        QAction *action = programMenu->addAction(label);
        action->setCheckable(true);
        action->setData(p.number);
        action->setToolTip(tr("Файл: %1\nЗадачи: %2")
                               .arg(p.file.isEmpty() ? tr("не задан") : p.file,
                                    p.tasks.join(QStringLiteral(", "))));
        programActionGroup->addAction(action);
        action->setChecked(p.number == selectedProg);

        const int num = p.number;
        connect(action, &QAction::triggered, this, [this, num]() {
            selectedProg = num;
            updateProgramLabels();
            debugApp() << "Selected program:" << QStringLiteral("prg%1").arg(num);
        });
    }
}

void ConfigDockWidget::updateProgramLabels()
{
    if (selectedProg >= 0) {
        buildButton->setText(tr("Build [prg%1]").arg(selectedProg));
        uploadButton->setText(tr("Upload [prg%1]").arg(selectedProg));
        if (progButton)
            progButton->setToolTip(tr("Выбрать программу (выбрана prg%1)").arg(selectedProg));
    } else {
        buildButton->setText(tr("Build"));
        uploadButton->setText(tr("Upload"));
        if (progButton)
            progButton->setToolTip(tr("Выбрать программу"));
    }
}

void ConfigDockWidget::updateProgramButtons()
{
    const bool enabled = m_hasPrograms && lbplc
                         && !lbplc->isProgramOperationRunning();
    for (QWidget *button : {static_cast<QWidget *>(progButton),
                            static_cast<QWidget *>(buildButton),
                            static_cast<QWidget *>(buildAllButton),
                            static_cast<QWidget *>(uploadButton),
                            static_cast<QWidget *>(uploadAllButton)}) {
        if (button)
            button->setEnabled(enabled);
    }
}

bool ConfigDockWidget::ensureConfigurationSavedForProgramOperation()
{
    if (!isModified() && !getCurrentFilePath().isEmpty())
        return true;

    QMessageBox msgBox(QMessageBox::Question,
                       tr("Внимание"),
                       tr("Конфигурация была изменена или не сохранена.\n"
                          "Сохранить перед сборкой или загрузкой?"),
                       QMessageBox::Ok | QMessageBox::Cancel,
                       this);
    if (msgBox.exec() != QMessageBox::Ok)
        return false;
    return saveFile();
}

lbupload::request ConfigDockWidget::makeProgramRequest(int prog) const
{
    lbupload::request req;
    const QString yamlFile = getCurrentFilePath();
    req.yamlFile = yamlFile;
    req.yamlHost = plcSelector ? plcSelector->currentText() : QString();
    if (!yamlFile.isEmpty())
        req.progPath = QFileInfo(yamlFile).absolutePath();
    if (prog >= 0)
        req.prog = QString::number(prog);
    return req;
}

void ConfigDockWidget::onCurrentFilePathChanged(const QString &newPath)
{
    const plc::CommandContext ctx = getCtxFromSelector();
    if (ctx.ipv6.isNull())
        return;

    const QString directoryPath = newPath.isEmpty()
        ? QString()
        : QFileInfo(newPath).absolutePath();
    emit pathChanged(ctx, directoryPath);
}

plc::CommandContext ConfigDockWidget::getCtxFromSelector()
{
    if (!plcSelector || !lbplc)
        return {};

    QStandardItemModel* model = qobject_cast<QStandardItemModel*>(plcSelector->model());
    if (!model)
        return {};

    const int row = plcSelector->currentIndex();
    QStandardItem *macItem = model->item(row, 1);
    if (!macItem)
        return {};

    const QString mac = macItem->text();
    if (mac.isEmpty())
        return {};

    return lbplc->getctx(lbyaml::MacToIPv6(mac), plcSelector->currentText());
}

QAction *ConfigDockWidget::getConfigureAction() const
{
    return confAction;
}
