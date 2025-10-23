#pragma once

#include <QMainWindow>
#include <QMenuBar>
#include <QWidget>
#include <QGridLayout>
#include <QToolButton>
#include <QPainter>

#include "SceneView.h"
#include "XProcess.h"
#include "utils/imgconvert.h"

namespace ads {
    class CDockManager;
    class CDockWidget;
}

class ObjectController;

#pragma warning(disable : 4996)

namespace process
{
    class ThumbnailButton : public QToolButton
    {
    public:
        void setThumbnail(const QPixmap& pixmap)
        {
            pixmap_ = pixmap;
            update();
        }

        void setThumbnail(const cv::Mat& image)
        {
            pixmap_ = utils::cvMatToQPixmap(image);
            update();
        }

    protected:
        void paintEvent(QPaintEvent* e) override
        {
            QPainter painter(this);

            // 1. 绘制边框（根据是否高亮）
            QColor borderColor = isChecked() ? QColor("#83dc60") : Qt::gray;
            painter.setPen(QPen(borderColor, 2));
            painter.drawRect(rect().adjusted(1, 1, -1, -1));

            // 2. 计算缩略图区域
            QRect contentRect = rect().adjusted(4, 4, -4, -20); // 上下预留边距和文字空间
            if (!pixmap_.isNull())
            {
                QSize scaled = pixmap_.size();
                scaled.scale(contentRect.size(), Qt::KeepAspectRatio);
                QPoint topLeft = contentRect.center() - QPoint(scaled.width() / 2, scaled.height() / 2);
                QRect pixmapRect(topLeft, scaled);
                painter.drawPixmap(pixmapRect, pixmap_);
            }

            // 3. 绘制文字（缩略图下方）
            QRect textRect = rect().adjusted(4, height() - 20, -4, -4);
            painter.setPen(Qt::black);
            painter.drawText(textRect, Qt::AlignCenter, text());
        }

    private:
        QPixmap pixmap_;
    };

    class WorkflowPanel : public QWidget
    {
    public:
        WorkflowPanel(QWidget* parent = nullptr) :
            QWidget(parent)
        {
            setFocusPolicy(Qt::ClickFocus);
        }

        // 外部可注入的回调逻辑
        std::function<void()> onFocusOut;

        void focusOutEvent(QFocusEvent* event) override
        {
            if (onFocusOut)
                onFocusOut();

            qDebug() << "focus out...";
            QWidget::focusOutEvent(event);
        }
    };

    class ONPIXEL_EXPORT UiHelper
    {
    public:
        QToolButton* start_btn_;
        QToolButton* pause_btn_;
        QToolButton* reset_btn_;
        QToolButton* apply_btn_;

        SceneView* central_;
        ProcessScheduler* queue_;
        VariablePanel* panel_;
        ObjectController* controller_;

        ads::CDockManager* manager_;
        ads::CDockWidget* variables_panel_dock_;
        ads::CDockWidget* controller_dock_;
        ads::CDockWidget* thumbnail_dock_;

        WorkflowPanel* workflow_;
        QHBoxLayout* layout_;
        QList<ThumbnailButton*> thumbnails_;
        QMap<ThumbnailButton*, XProcess*> btn2proc_;

        void setupUi(QWidget* win); // setupUi

        void retranslateUi(QWidget* win); // retranslateUi
    };

}
