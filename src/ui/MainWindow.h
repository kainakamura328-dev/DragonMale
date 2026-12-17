#pragma once

#include <QMainWindow>
#include <QElapsedTimer>
#include <QAudioFormat>

class QLabel;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QPushButton;
class QTextEdit;
class QProgressBar;
class QAudioSource;
class QIODevice;
class QTimer;
class QStackedWidget;
class QTableWidget;
class QMediaDevices;
class AppController;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void buildUi();
    void loadSettings();
    void saveSettings();
    void updateStatus(const QString &message);
    void refreshAudioDevices();
    void startMicrophone();
    void stopMicrophone();
    void updateAudioLevel(const QByteArray &data);

    AppController *controller_{};
    QLabel *connectionStatus_{};
    QLabel *latencyStatus_{};
    QLabel *micStatus_{};
    QLabel *micDuration_{};
    QComboBox *audioDevice_{};
    QProgressBar *audioLevel_{};
    QPushButton *micStartButton_{};
    QPushButton *micStopButton_{};
    QAudioSource *audioSource_{};
    QIODevice *audioInputDevice_{};
    QTimer *audioTimer_{};
    QMediaDevices *mediaDevices_{};
    QAudioFormat::SampleFormat audioSampleFormat_{QAudioFormat::Int16};
    QElapsedTimer audioElapsed_;
    qint64 capturedBytes_{};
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
    QStackedWidget *pageStack_{};
    QTableWidget *historyTable_{};
};
