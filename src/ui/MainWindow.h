#pragma once

#include <QMainWindow>
#include <QElapsedTimer>
#include <QAudioFormat>
#include <QVector>
#include <vector>
#include <memory>
#include "audio/WasapiLoopbackCapture.h"
#include "adapters/whispercpp/WhisperCppStt.h"
#include "core/SemanticChunker.h"
#include <QQueue>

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
class QLineEdit;
class QThread;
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
    void appendCapturedAudio(const QByteArray &data);
    void transcribeCapturedAudio();
    void processStreamingChunks();
    void appendHistoryEntry(const QString &source, const QString &translation);
    struct PendingTranslation { QString label, text, sourceLanguage, targetLanguage; };
    void updateLiveCaptions();

    AppController *controller_{};
    QLabel *connectionStatus_{};
    QLabel *latencyStatus_{};
    QLabel *micStatus_{};
    QLabel *micDuration_{};
    QComboBox *audioDevice_{};
    QProgressBar *audioLevel_{};
    QCheckBox *pcLoopbackEnabled_{};
    QLabel *pcAudioStatus_{};
    std::unique_ptr<WasapiLoopbackCapture> pcLoopback_;
    WhisperCppStt *whisperMic_ = nullptr;
    WhisperCppStt *whisperPc_ = nullptr;
    QThread *whisperMicThread_ = nullptr;
    QThread *whisperPcThread_ = nullptr;
    bool whisperReady_ = false;
    QString lastMicPartial_;
    QString lastPcPartial_;
    QString micPartialText_;
    QString pcPartialText_;
    bool micEndpointPending_ = false;
    bool pcEndpointPending_ = false;
    SemanticChunker micSemanticChunker_;
    SemanticChunker pcSemanticChunker_;
    QQueue<PendingTranslation> translationQueue_;
    QPushButton *micStartButton_{};
    QPushButton *micStopButton_{};
    QAudioSource *audioSource_{};
    QIODevice *audioInputDevice_{};
    QTimer *audioTimer_{};
    QTimer *streamingTimer_{};
    bool streamingCaptureActive_ = false;
    QMediaDevices *mediaDevices_{};
    QAudioFormat::SampleFormat audioSampleFormat_{QAudioFormat::Int16};
    QAudioFormat captureFormat_;
    QByteArray pendingAudioBytes_;
    QLineEdit *cloudflareAccountIdEdit_{};
    QLineEdit *cloudflareApiTokenEdit_{};
    QPushButton *transcribeButton_{};
    QLabel *sttStatus_{};
    QThread *transcriptionThread_{};
    QElapsedTimer audioElapsed_;
    qint64 capturedBytes_{};
    quint64 sessionGeneration_ = 0;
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
    QPushButton *dashboardNav_{};
    QTableWidget *historyTable_{};
};
