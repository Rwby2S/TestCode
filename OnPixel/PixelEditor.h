#pragma once

#include <QMainWindow>
#include "Common.h"

class QLabel;
class ProcessDesigner;
class VariableEditor;

namespace pixel
{
    class UiHelper;
}

class ONPIXEL_EXPORT PixelEditor : public QMainWindow
{
    Q_OBJECT

public:
    PixelEditor(QWidget* parent = nullptr);
    ~PixelEditor();

    void setScene(const QImage& image, const QString& title = "主视图");

    const pixel::UiHelper* handler() const { return helper_; };

public slots:
    void handleShortcut(const QString& action);

private:
    pixel::UiHelper* helper_;
    QLabel* status_;
    ProcessDesigner* designer_ = nullptr;
    VariableEditor* editor_ = nullptr;
};
