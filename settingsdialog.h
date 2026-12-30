#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>
#include <QObject>
#include <QLabel>
#include <QComboBox>

class QListWidget;
class QStackedWidget;
class MainWindow;
class QCheckBox;
class QSpinBox;
class QPushButton;

class SettingsDialog  : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    virtual ~SettingsDialog() = default;

private slots:
    void onCategoryChanged(int index);
    void saveSettings();

private:
    MainWindow* p_mainWindow = nullptr;
    void setupUi();

    QListWidget *sidebarMenu = nullptr;
    QStackedWidget *pagesContainer = nullptr;
    QComboBox *strategyCombo = nullptr;
    QCheckBox *ignoreCpuModuleCheck = nullptr;
    QComboBox *flowLevelCombo = nullptr;
    QComboBox *styleYamlCombo = nullptr;
    QComboBox *colorRootKeysCombo = nullptr;
    QComboBox *colorInnerKeysCombo = nullptr;
    QComboBox *colorPunctuationCombo = nullptr;
    QComboBox *colorValuesCombo = nullptr;
    QComboBox *colorListsCombo = nullptr;
    QComboBox *colorStringsCombo = nullptr;
    QComboBox *colorCommentsCombo = nullptr;
    QComboBox *colorCKeywordCombo = nullptr;
    QComboBox *colorCTypeCombo = nullptr;
    QComboBox *colorCNumberCombo = nullptr;
    QComboBox *colorCStringCombo = nullptr;
    QComboBox *colorCCommentCombo = nullptr;
    QComboBox *colorCPreprocessorCombo = nullptr;
    QComboBox *colorStKeywordCombo = nullptr;
    QComboBox *colorStTypeCombo = nullptr;
    QComboBox *colorStNumberCombo = nullptr;
    QComboBox *colorStStringCombo = nullptr;
    QComboBox *colorStCommentCombo = nullptr;
    QCheckBox *autoIndentCheck = nullptr;
    QComboBox *appLogLevelCombo = nullptr;
    QComboBox *plcLogLevelCombo = nullptr;
    QSpinBox *maxLogBlockSpin = nullptr;
    QComboBox *languageCombo = nullptr;
    QSpinBox *maxFirmwareRetriesSpin = nullptr;
    QSpinBox *maxConfigReadRetriesSpin = nullptr;

    QLabel *toolchainStatusLabel = nullptr;
    QLabel *toolchainBinLabel = nullptr;
    QLabel *toolchainExternalLabel = nullptr;
    QPushButton *btnToolchainInstall = nullptr;
    QPushButton *btnToolchainInstallFromArchive = nullptr;
    QPushButton *btnToolchainVerify = nullptr;
    QPushButton *btnToolchainRemove = nullptr;

    QWidget* createFirmwareSettings();
    QWidget* createYAMLSettings();
    QWidget* createProgramSettings();
    QWidget* createLogSettings();
    QWidget* createLanguageSettings();
    QWidget* createRtuSettings();
    QWidget* createToolchainSettings();

    void updateRepoStatusLabel(QLabel *label);
    void updateRtuStatusLabel(QLabel *label);
    void updateToolchainUi();

    struct ColorItem {
        QString name;
        Qt::GlobalColor color;
    };
    void populateColorComboBox(QComboBox *combo, int currentSelectedColor, const QList<ColorItem> &colors);


    QWidget* createSettingsLine(QWidget *mainWidget,
                                QPushButton **outResetButton = nullptr,
                                QLabel **outStatusLabel = nullptr);

    template <typename T, typename AppSetter>
    void updateSettings(QWidget* widget, T newValue, T oldValue, AppSetter setter){
        if (!widget)
            return;
        if (newValue != oldValue)
            setter(newValue);
    }

};

#endif // SETTINGSDIALOG_H
