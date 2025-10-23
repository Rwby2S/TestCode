#include "ProcessDesigner.h"
#include "ui_ProcessDesigner.h"

#include <QLabel>
#include <QScrollBar>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

#include "Common.h"
#include "DockAreaWidget.h"
#include "SceneView.h"
#include "VariablePanel.h"
#include "utils/blobs.h"

#pragma warning(disable : 4996)
using namespace process;

class HScrollArea : public QScrollArea
{
public:
    using QScrollArea::QScrollArea;

protected:
    void wheelEvent(QWheelEvent* event) override
    {
        if (event->angleDelta().x() == 0 && event->angleDelta().y() != 0)
        {
            int delta = event->angleDelta().y();
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta);
            event->accept();
        }
        else
        {
            QScrollArea::wheelEvent(event);
        }
    }
};

ProcessDesigner::ProcessDesigner(QWidget* parent) :
    QWidget(parent), helper_(new UiHelper)
{
    helper_->setupUi(this);

    connect(this, &ProcessDesigner::ActiveTabChanged, this, [this](const QString& current, const QString& previous) {
        qDebug() << current << previous;
    });
    connect(helper_->start_btn_, &QToolButton::clicked, this, &ProcessDesigner::start);
    connect(helper_->pause_btn_, &QToolButton::clicked, this, &ProcessDesigner::pause);
    connect(helper_->reset_btn_, &QToolButton::clicked, this, [this](bool checked) {
        reset(true);
    });
    connect(helper_->apply_btn_, &QToolButton::clicked, this, [this](bool checked) {
        Confirmed();
    });

    connect(helper_->queue_, &ProcessScheduler::procAdded, this, &ProcessDesigner::addProc);
    connect(helper_->queue_, &ProcessScheduler::procUpdated, this, [this](XProcess* proc) {
        for (auto btn : helper_->btn2proc_.keys())
        {
            if (helper_->btn2proc_[btn] == proc)
            {
                btn->setText(proc->getName());
                btn->setThumbnail((*proc)["image"].value<cv::Mat>());
                btn->update();
                btn->click();
            }
        }
    });
    connect(helper_->panel_, &VariablePanel::variableSelected, this, [this](const QString& key, const QVariant& value) {
        if (value.canConvert<QObject*>())
        {
            const auto& object = value.value<QObject*>();
            helper_->controller_->setObject(object);

            if (value.canConvert<ShapeWrapper*>())
            {
                QGraphicsScene* scene = helper_->central_->scene();
                for (auto* item : scene->items())
                    if (item->zValue() != -1)
                        scene->removeItem(item);

                const auto& wrapper = value.value<ShapeWrapper*>();

                // 创建多边形图元
                QGraphicsPolygonItem* item = scene->addPolygon(
                    wrapper->contour(),
                    QPen(Qt::green, 1), // 边框颜色和宽度
                    QBrush(Qt::green) // 填充颜色
                );

                // 可选：让它可以被选中/拖动
                item->setFlag(QGraphicsItem::ItemIsSelectable);
            }
        }
        else if (value.canConvert<cv::Mat>())
        {
            const auto& image = value.value<cv::Mat>();
            helper_->central_->setBackground(image);
        }
    });
}

ProcessDesigner::~ProcessDesigner()
{
    delete helper_;
}

QVariantMap ProcessDesigner::userData() const
{
    return helper_->queue_->processes().back()->getUserData();
}

void ProcessDesigner::closeEvent(QCloseEvent* event)
{
    //if (helper_->apply_btn_->isChecked())
    //    emit Confirmed(); // 自定义信号
    QWidget::closeEvent(event);
}

void ProcessDesigner::start()
{
    qDebug() << "start...";
    helper_->queue_->start();
}

void ProcessDesigner::pause()
{
    qDebug() << "pause...";
}

void ProcessDesigner::reset(bool keep_start)
{
    qDebug() << "reset...";
    helper_->queue_->reset(keep_start);
    helper_->apply_btn_->setChecked(false);

    for (int i = helper_->layout_->count() - 1; i >= (int)keep_start; --i)
    {
        QLayoutItem* item = helper_->layout_->takeAt(i);
        if (!item)
            continue;

        if (QWidget* widget = item->widget())
        {
            widget->setParent(nullptr); // 从布局中移除，但不销毁控件
            widget->deleteLater(); // 如果希望销毁控件

            if (auto* btn = dynamic_cast<process::ThumbnailButton*>(widget))
                helper_->btn2proc_.remove(btn);
        }
    }
}

XProcess::XProcess(QObject* parent) :
    QObject(parent)
{
    m_State = XState::Pending;

    connect(this, &XProcess::changedState, this, [this](const XState& state) {
        qDebug() << m_Name.toLocal8Bit().constData() << "is" << state;
    });

    //connect(this, &XProcess::changedPrev, this, [this]() {
    //    for (auto it = m_UserData.begin(); it != m_UserData.end();)
    //        it = it.key() != "image" ? m_UserData.erase(it) : ++it;
    //});
}

void ProcessDesigner::addScene(const QImage& image, QString title)
{
    XProcess* process = new XProcess(helper_->queue_);
    process->setName(title);
    helper_->central_->setBackground(image);
    (*process)["image"] = QVariant::fromValue(utils::QImageToCvMat(image));
    addProc(process);
}

void ProcessDesigner::addProc(XProcess* proc)
{
    if (!helper_->queue_->processes().isEmpty())
    {
        auto last = helper_->queue_->last()->getAlgorithm();
        proc->setPrev(Watcher<XAlgorithm>(last));
    }

    helper_->queue_->append(proc);

    // 添加缩略图
    auto btn = new process::ThumbnailButton;
    btn->setFixedSize(85, 85);
    btn->setText(proc->getName());
    btn->setCheckable(true);
    btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    btn->setThumbnail((*proc)["image"].value<cv::Mat>());
    helper_->layout_->addWidget(btn);

    connect(proc, &XProcess::changedName, btn, &process::ThumbnailButton::setText);

    // 保存到成员变量用于取消高亮
    helper_->btn2proc_[btn] = proc;
    connect(btn, &process::ThumbnailButton::clicked, this, [this, btn]() {
        QString previous;

        for (auto th : helper_->btn2proc_.keys())
        {
            if (th->isChecked() && th != btn)
                previous = th->text();
            th->setChecked(false);
        }

        btn->setChecked(true);
        if (auto process = helper_->btn2proc_[btn])
        {
            helper_->central_->setBackground((*process)["image"].value<cv::Mat>());
            helper_->controller_->setObject(process);
            helper_->panel_->setVariantMap(process->getUserData());

            qDebug() << "XProcess" << process->getName();
            const auto& names = process->dynamicPropertyNames();
            for (const QByteArray& name : names)
            {
                QVariant value = process->property(name);
                qDebug() << name << "=" << value;
            }

            emit ActiveTabChanged(btn->text(), previous);
        }
    });

    // 显示最后的结果
    btn->click();
}
