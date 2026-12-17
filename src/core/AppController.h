#pragma once
#include <QObject>

class AppController final : public QObject {
    Q_OBJECT
public:
    explicit AppController(QObject *parent = nullptr) : QObject(parent) {}
};
