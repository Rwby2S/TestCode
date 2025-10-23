#pragma once

#include <QWidget>
#include "Common.h"

namespace process
{
    class UiHelper;
}

class XProcess;

class ProcessDesigner : public QWidget
{
    Q_OBJECT

    DEF_PROPERTY(bool, Applicable)

public:
    void addScene(const QImage& image, QString title);
    void addProc(XProcess* proc);

public:
    ProcessDesigner(QWidget* parent = nullptr);
    ~ProcessDesigner();

    QVariantMap userData() const;
    const process::UiHelper* handler() const { return helper_; };

protected:
    void closeEvent(QCloseEvent* event) override;

signals:
    void Confirmed(); // 可选信号
    void ActiveTabChanged(const QString& current, const QString& previous);

public slots:
    void start();
    void pause();
    void reset(bool keep_start = true);

private:
    process::UiHelper* helper_;
};
