#pragma once

#include <QMainWindow>

class QLabel;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QPushButton;
class QTextEdit;
class AppController;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void buildUi();
    void loadSettings();
    void saveSettings();
    void updateStatus(const QString &message);

    AppController *controller_{};
    QLabel *connectionStatus_{};
    QLabel *latencyStatus_{};
    QComboBox *inputLanguage_{};
    QComboBox *outputLanguage_{};
    QComboBox *quality_{};
    QComboBox *voice_{};
    QComboBox *emotion_{};
    QDoubleSpinBox *speed_{};
    QCheckBox *speakerAdaptation_{};
    QCheckBox *autoSpeed_{};
    QCheckBox *autoSend_{};
    QTextEdit *sourceText_{};
    QTextEdit *translatedText_{};
    QPushButton *startButton_{};
    QPushButton *stopButton_{};
};
