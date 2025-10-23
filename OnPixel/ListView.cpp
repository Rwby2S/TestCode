#include "ListView.h"

#include <QApplication>
#include <QMouseEvent>
#include <QListView>
#include <QStandardItemModel>
#include <QInputDialog>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QFormLayout>
#include <QListWidget>
#include <QDialogButtonBox>
#include <QTextEdit>

#include <opencv2/imgcodecs.hpp>
//#include <nlohmann/json.hpp>
//using json = nlohmann::json;

#include "Drawable.h"
#include "SceneView.h"
#include "utils/labelme.h"
#include "utils/imgconvert.h"

#include "ShapePropertyEditor.h"

class LabelFactory
{
public:
    LabelFactory() :
        counter_(0) {}

    // 创建一个新的标签项，text 为标签名称
    QStandardItem* createLabel(const QString& text, bool& is_new)
    {
        QStandardItem* item = new QStandardItem(text);

        if (named_colors_.find(text) == named_colors_.end())
        {
            // 使用黄金分割数生成不同的色相
            // 黄金分割数的共轭值约为 0.618，利用此值生成0～1之间的色相
            double goldenRatioConjugate = 0.61803398875;
            double hueFraction = fmod(counter_ * goldenRatioConjugate, 1.0);
            counter_++;
            counter_ = fmod(counter_, 30); // 最多 30 个颜色

            // 将色相转换为角度 (0 ~ 360)
            int hue = static_cast<int>(hueFraction * 360);

            // 使用 HSV 模型生成颜色，饱和度和明度可以根据需要调整
            QColor color = QColor::fromHsv(hue, 200, 255);
            item->setData(color, Qt::UserRole);
            named_colors_[text] = color;
            is_new = true;
        }
        else
            item->setData(named_colors_[text], Qt::UserRole);

        return item;
    }

    void clear()
    {
        counter_ = 0;
        named_colors_.clear();
    }

private:
    double counter_; // 用于生成不同色相的计数器
    QMap<QString, QColor> named_colors_;
};

LabelInputDialog::LabelInputDialog(const QVector<QString>& labels, QString title, QString text, QWidget* parent) :
    QDialog(parent)
{
    setWindowTitle(title);

    // 创建表单布局，用于输入标签名称、Group ID、描述
    label_name_edit_ = new QLineEdit(this);
    label_name_edit_->setPlaceholderText(text);
    connect(label_name_edit_, &QLineEdit::editingFinished, this, &LabelInputDialog::postProcess);

    group_id_edit_ = new QLineEdit(this);
    group_id_edit_->setPlaceholderText("Group ID");
    group_id_edit_->setValidator(new QRegExpValidator(QRegExp(R"(\d*)"), group_id_edit_));

    auto layout = new QVBoxLayout();
    setLayout(layout);

    auto layoutEdit = new QHBoxLayout();
    layoutEdit->addWidget(label_name_edit_, 6);
    layoutEdit->addWidget(group_id_edit_, 2);
    layout->addLayout(layoutEdit);

    button_box_ = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        Qt::Horizontal,
        this);
    layout->addWidget(button_box_);

    connect(button_box_, &QDialogButtonBox::accepted, this, &LabelInputDialog::validate);
    connect(button_box_, &QDialogButtonBox::rejected, this, &LabelInputDialog::reject);

    label_list_ = new QListWidget(this);
    for (const QString& label : labels)
        label_list_->addItem(label);

    layout->addWidget(label_list_);
    connect(label_list_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* current, QListWidgetItem*) {
        if (current)
            label_name_edit_->setText(current->text());
    });
    connect(label_list_, &QListWidget::itemDoubleClicked, this, &LabelInputDialog::validate);

    description_edit_ = new QTextEdit(this);
    description_edit_->setPlaceholderText("Label description");
    description_edit_->setFixedHeight(50);
    layout->addWidget(description_edit_);
}

void LabelInputDialog::postProcess() const
{
    // 从 QLineEdit 获取文本（返回 QString）
    QString text = label_name_edit_->text();
    // 使用 QString::trimmed() 去除首尾空白字符
    text = text.trimmed();
    // 将处理后的文本重新设置回 QLineEdit
    label_name_edit_->setText(text);
}

void LabelInputDialog::validate()
{
    if (!label_name_edit_->isEnabled())
    {
        this->accept();
        return;
    }

    postProcess();
    this->accept();
}

#include <QStyledItemDelegate>
#include <QPainter>

class ColorDelegate : public QStyledItemDelegate
{
public:
    explicit ColorDelegate(QObject* parent = nullptr) :
        QStyledItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;
};

void ColorDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    painter->save();

    // **初始化样式**
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();

    // **计算颜色块的区域**
    QRect colorRect(option.rect.x() + 5, option.rect.y() + 5, 15, option.rect.height() - 10);

    // 获取颜色信息（假设颜色存储在 Qt::UserRole 角色）
    QColor color = index.data(Qt::UserRole).value<QColor>();

    // **先绘制颜色块，避免被覆盖**
    painter->setBrush(color);
    painter->setPen(Qt::NoPen);
    painter->drawRect(colorRect);

    painter->restore();

    // **调整文本区域**
    QStyleOptionViewItem optText = opt;
    optText.rect.setLeft(colorRect.right() + 5); // **文本右移，避免遮挡颜色块**

    // **绘制文本**
    style->drawControl(QStyle::CE_ItemViewItem, &optText, painter, optText.widget);
}

QSize ColorDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(25);
    size.setWidth(size.width() + 25);
    return size;
}

bool ColorDelegate::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
    // 如果事件是点击事件，调整交互区域
    if (event->type() == QEvent::MouseButtonPress)
    {
        QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);

        // 计算复选框的交互区域
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
        QRect checkRect = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &opt);

        // 计算颜色块区域
        QRect colorRect(option.rect.x() + 5, option.rect.y() + 5, 15, option.rect.height() - 10);
        checkRect.adjust(colorRect.right() + 5, 0, colorRect.right() + 5, 0);

        // 判断点击是否在复选框的交互区域内
        if (checkRect.contains(mouseEvent->pos()))
        {
            // 执行复选框点击的处理
            bool state = index.data(Qt::CheckStateRole).toBool();
            model->setData(index, (state ? Qt::Unchecked : Qt::Checked), Qt::CheckStateRole); // 切换复选框状态
            return true;
        }

        // 如果点击的是颜色块
        if (colorRect.contains(mouseEvent->pos()))
        {
            // 可以执行颜色相关的操作
            // ...
            qDebug() << "click on color button";
            return true;
        }

        if (opt.rect.contains(mouseEvent->pos()))
        {
            return QStyledItemDelegate::editorEvent(event, model, option, index);
        }
    }

    return QStyledItemDelegate::editorEvent(event, model, option, index);
}

void LabelListView::setRelatedView(SceneView* view, ShapeListView* shapes)
{
    connect(view, &SceneView::ShapeAdded, this, [this, shapes](Drawable* shape) {
        if (shape->getLabel().isEmpty())
        {
            QStandardItem* item = addLabel();
            if (item)
            {
                shape->setLabel(item->text());
                shape->setLineColor(item->data(Qt::UserRole).value<QColor>());
                shapes->addShape(shape);
            }
            else
                shape->deleteLater();
        }
        else
            shapes->addShape(shape);
    });

    connect(view, &SceneView::ShapesAdded, this, [this, view, shapes](const QVector<Drawable*>& adding) {
        QStandardItem* item = addLabel();
        if (item)
        {
            for (auto shape : adding)
            {
                shape->setLabel(item->text());
                shape->setLineColor(item->data(Qt::UserRole).value<QColor>());
                shapes->addShape(shape);
            }
        }
        else
        {
            for (auto shape : adding)
            {
                view->scene()->removeItem(shape);
                shape->deleteLater();
            }
        }
    });
}

QVector<QString> LabelListView::getLabels() const
{
    QVector<QString> labels;
    for (int i = 0; i < model_->rowCount(); i++)
    {
        QStandardItem* item = model_->item(i, 0);
        labels.append(item->text());
    }

    return labels;
}

QStandardItem* LabelListView::addLabel(QString text)
{
    QStandardItem* item = nullptr;

    if (text.isEmpty())
    {
        QVector<QString> labels = getLabels();
        LabelInputDialog dlg(labels);

        if (dlg.exec() == QDialog::Accepted)
        {
            text = dlg.labelName();
        }
    }

    if (!text.isEmpty())
    {
        bool is_new = false;
        item = factory_->createLabel(text, is_new);
        item->setSelectable(true);
        if (is_new)
            model_->appendRow(item);
    }

    return item;
}

QColor LabelListView::updateLabel(const QString& label)
{
    for (int i = 0; i < model_->rowCount(); i++)
    {
        QStandardItem* item = model_->item(i, 0);
        if (item->text() == label)
            return item->data(Qt::UserRole).value<QColor>();
    }

    bool is_new = true;
    QStandardItem* item = factory_->createLabel(label, is_new);
    item->setSelectable(true);
    model_->appendRow(item);
    return item->data(Qt::UserRole).value<QColor>();
}

void LabelListView::deleteLabel()
{
    QModelIndex index = this->currentIndex();
    if (!index.isValid())
    {
        QMessageBox::information(this, "提示", "请选择一个标签进行删除！");
        return;
    }
    model_->removeRow(index.row());
}

void LabelListView::clear() const
{
    model_->clear();
    factory_->clear();
}

LabelListView::LabelListView(QWidget* parent) :
    QListView(parent), factory_(new LabelFactory{})
{
    model_ = new QStandardItemModel(this);
    setItemDelegate(new ColorDelegate(this));
    setModel(model_);
}

ShapeListView::ShapeListView(QWidget* parent) :
    QListView(parent)
{
    model_ = new QStandardItemModel(this);
    setItemDelegate(new ColorDelegate(this));
    setModel(model_);
    setSelectionMode(ExtendedSelection);

    connect(model_, &QStandardItemModel::dataChanged, this, [&](const QModelIndex& topLeft, const QModelIndex& bottomRight, const QVector<int>& roles) {
        if (roles.contains(Qt::CheckStateRole) || roles.isEmpty())
        {
            Qt::CheckState state = static_cast<Qt::CheckState>(topLeft.data(Qt::CheckStateRole).toInt());
            QStandardItem* item = model_->itemFromIndex(topLeft);
            item2shape_[item]->setVisible(state == Qt::Checked);
        }
    });

    connect(selectionModel(), &QItemSelectionModel::selectionChanged, this, [this](const QItemSelection& selected, const QItemSelection& deselected) {
        // 遍历取消选中的项
        for (const QItemSelectionRange& range : deselected)
        {
            for (int row = range.top(); row <= range.bottom(); ++row)
            {
                QModelIndex index = model_->index(row, 0);
                if (!index.isValid())
                    continue;

                QStandardItem* item = model_->itemFromIndex(index);
                auto it = item2shape_.find(item);
                if (it != item2shape_.end())
                {
                    it.value()->setIsSelecting(false);
                }
            }
        }

        // 遍历选中的项
        for (const QItemSelectionRange& range : selected)
        {
            for (int row = range.top(); row <= range.bottom(); ++row)
            {
                QModelIndex index = model_->index(row, 0);
                if (!index.isValid())
                    continue;

                QStandardItem* item = model_->itemFromIndex(index);
                auto it = item2shape_.find(item);
                if (it != item2shape_.end())
                {
                    it.value()->setIsSelecting(true);
                }
            }
        }
    });
}

void ShapeListView::setRelatedView(SceneView* view, LabelListView* labels)
{
    connect(view, &SceneView::SelectionChanged, this, [this](const QSet<Drawable*>& selected, const QSet<Drawable*>& deselected) {
        // 遍历取消选中的项
        for (const Drawable* shape : deselected)
        {
            QPersistentModelIndex index = shape->data(Qt::UserRole).value<QPersistentModelIndex>();
            selectionModel()->setCurrentIndex(index, QItemSelectionModel::Clear);
        }

        // 遍历选中的项
        for (const Drawable* shape : selected)
        {
            QPersistentModelIndex index = shape->data(Qt::UserRole).value<QPersistentModelIndex>();
            selectionModel()->setCurrentIndex(index, QItemSelectionModel::Select);
        }
    });

    connect(this, &ShapeListView::changedShapeLabel, labels, [this, labels](QStandardItem* item, const QString& label) {
        QColor color = labels->updateLabel(label);
        Drawable* shape = item2shape_[item];
        shape->setLineColor(color);
        item->setData(color, Qt::UserRole);
    });

    view_ = view;
}

QStandardItem* ShapeListView::addShape(Drawable* shape)
{
    QStandardItem* item = new QStandardItem(shape->getLabel());
    item->setData(shape->getLineColor(), Qt::UserRole);
    item->setSelectable(true);
    item->setCheckable(true);
    item->setEditable(false);
    item->setCheckState(Qt::Checked);
    item2shape_[item] = shape;
    model_->appendRow(item);

    QPersistentModelIndex index = item->index(); // 获取 QStandardItem 的索引
    shape->setData(Qt::UserRole, index);

    connect(shape, &Drawable::aboutToBeDeleted, this, [this, item]() {
        model_->removeRow(item->row());
        item2shape_.remove(item);
        selectionModel()->clearSelection();
    });

    connect(shape, &Drawable::changedLabel, this, [this, item](const QString& label) {
        item->setText(label);
        emit changedShapeLabel(item, label);
    });

    return item;
}

QVector<Drawable*> ShapeListView::getShapes() const
{
    QVector<Drawable*> res;
    for (int i = 0; i < model_->rowCount(); ++i)
    {
        QModelIndex index = model_->index(i, 0);
        QStandardItem* item = model_->itemFromIndex(index);

        if (item->checkState() == Qt::Checked)
            res.append(item2shape_[item]);
    }
    return res;
}

void ShapeListView::deleteShape()
{
    QModelIndex index = this->currentIndex();
    if (!index.isValid())
    {
        QMessageBox::information(this, "提示", "请选择一个有效的形状进行删除！");
        return;
    }
    model_->removeRow(index.row());
}

void ShapeListView::clear()
{
    model_->clear();
    item2shape_.clear();
}

void ShapeListView::mousePressEvent(QMouseEvent* event)
{
    QModelIndex index = indexAt(event->pos());
    if (!index.isValid()) // 空白区域
        clearSelection(); // 清空选择
    QListView::mousePressEvent(event); // 继续处理默认事件
}

void ShapeListView::mouseDoubleClickEvent(QMouseEvent* event)
{
    QModelIndex index = indexAt(event->pos());
    if (index.isValid())
    {
        QStandardItem* item = model_->itemFromIndex(index);
        Drawable* shape = item2shape_[item];

        ShapePropertyEditor* editor = new ShapePropertyEditor(this);
        editor->setShape(shape);
        editor->show();
    }

    QListView::mouseDoubleClickEvent(event); // 继续处理默认事件
}

FileListView::FileListView(QWidget* parent) :
    QListView(parent)
{
    model_ = new QStandardItemModel(this);
    setModel(model_);
}

void FileListView::addFile(const QString& filePath, bool open)
{
    QStandardItem* item = new QStandardItem(filePath);
    item->setCheckable(true);
    checkAnno(item);
    model_->appendRow(item);

    if (open)
    {
        QModelIndex index = model_->indexFromItem(item);
        setCurrentIndex(index);
        scrollTo(index);
    }
}

void FileListView::setFolder(const QString& folder, const QString& file)
{
    // 清空之前的文件
    model_->clear();

    QStringList filters;
    filters << "*.png"
            << "*.jpg"
            << "*.jpeg"
            << "*.bmp";

    QDirIterator it(folder, filters, QDir::Files, QDirIterator::Subdirectories);
    bool first = true;

    while (it.hasNext())
    {
        QString filePath = it.next();
        addFile(filePath, first);
        first = false;
    }

    if (file.isEmpty())
        return;

    for (int i = 0; i < model_->rowCount(); ++i)
    {
        QModelIndex index = model_->index(i, 0);
        QStandardItem* item = model_->itemFromIndex(index);
        QFileInfo info(item->text());

        if (info.completeBaseName() == file)
        {
            setCurrentIndex(index);
            scrollTo(index);
            break;
        }
    }
}

void FileListView::setRelatedView(SceneView* view, LabelListView* labels, ShapeListView* list)
{
    view_ = view;
    labels_ = labels;

    connect(selectionModel(), &QItemSelectionModel::currentChanged, this, [this, view, labels, list](const QModelIndex& current, const QModelIndex& previous) {
        // 保存上一项批注
        saveAnno(previous, list->getShapes(), previous.data(Qt::UserRole).toString());

        labels->clear();
        view->scene()->clear();

        QStandardItem* item = model_->itemFromIndex(current);
        view->setBackground(QImage(item->text()));

        QVector<Drawable*> shapes;
        loadAnno(shapes);
        for (Drawable* shp : shapes)
        {
            list->addShape(shp);
            shp->setViewPort(view);
            view->scene()->addItem(shp);
        }

        emit CurrentChanged(item->text());
    });
}

void FileListView::saveAnno(QModelIndex index, const QVector<Drawable*>& shapes, const QString& path)
{
    if (!index.isValid())
        return;

    QStandardItem* item = model_->itemFromIndex(index);
    QFileInfo info(item->text());

    QString imagePath = info.fileName();
    QString savePath = !path.isEmpty() ? path : info.path() + "/" + info.completeBaseName() + ".json";

    QImage qImage = view_->getBackground();
    cv::Mat srcMat = utils::QImageToCvMat(qImage);

    qDebug() << savePath;
    labelme::model mdl = labelme::parse(savePath.toStdString());
    mdl.image_data = srcMat;
    mdl.height = mdl.image_data.rows;
    mdl.width = mdl.image_data.cols;
    mdl.image_path = imagePath.toStdString();
    mdl.pixel_size = mdl.shapes.empty() ? view_->getPixelSize() : mdl.pixel_size;
    mdl.shapes.clear();

    QVariantList previous = mdl.meta["__global__"].toList();
    mdl.meta = m_UserData;

    if (!process_.isEmpty())
    {
        QVariantList globalQueue;
        for (const auto& proc : process_)
        {
            if (proc && proc->getAlgorithm())
            {
                QVariantMap algoMap = proc->getAlgorithm().dump().toVariantMap(); // 假设 dump() 返回 QVariantMap
                globalQueue.append(algoMap);
            }
        }
        mdl.meta["__global__"] = globalQueue;
    }
    else
        mdl.meta["__global__"] = previous;

    for (int i = 0; i < shapes.size(); i++)
    {
        auto shapeName = shapes[i]->getShapeType();
        labelme::shape_type ty = labelme::to_shape_type(shapeName.toStdString());

        std::vector<cv::Point> pts;
        for (const auto& ctrl : shapes[i]->getControlPoints())
            pts.emplace_back(ctrl->scenePos().x(), ctrl->scenePos().y());

        labelme::shape* shp = mdl.append(pts, ty, shapes[i]->getLabel().toStdString());
        if (shapes[i]->getAlgorithm())
            shp->meta = shapes[i]->getAlgorithm().dump().toVariantMap();
    }

    mdl.dump(savePath.toStdString());
    item->setCheckState(Qt::Checked);
    emit SaveFinished(savePath);
}

void FileListView::loadAnno(const QString& path, QVector<Drawable*>& shapes)
{
    shapes.clear();
    labelme::model mdl = labelme::parse(path.toStdString());

    // 解析用户数据和处理队列
    m_UserData = mdl.meta;
    QVector<XProcess*> process;
    QVariantList globalQueue = mdl.meta["__global__"].toList(); // 取出全局队列
    for (const auto& var : globalQueue)
    {
        QVariantMap data = var.toMap(); // 转成 QVariantMap
        QJsonObject json = QJsonObject::fromVariantMap(data); // 转成 QJsonObject
        auto* proc = new XProcess;

        QString name = data["name"].toString(); // 读取 name
        auto algo = MetaPtr<XAlgorithm>::Create(name, proc);

        algo.parse(json); // parse 接收 QJsonObject
        proc->setAlgorithm(algo);

        process.append(proc);
    }

    emit Loaded(process);

    for (const auto& shp : mdl.shapes)
    {
        QStandardItem* item = labels_->addLabel(shp.label.c_str());

        Drawable* shape = new Drawable(
            item->text(),
            item->data(Qt::UserRole).value<QColor>(),
            labelme::to_string(shp.type).c_str());

        if (!shp.meta.isEmpty())
        {
            QJsonObject json = QJsonObject::fromVariantMap(shp.meta); // 转成 QJsonObject
            QString name = shp.meta["name"].toString();
            auto algo = MetaPtr<XAlgorithm>::Create(name, shape);
            algo.parse(json);
            shape->setAlgorithm(algo);
        }

        // 添加控制点
        if (shp.type != labelme::shape_type::rectangle)
        {
            for (const auto& pt : shp.points)
            {
                cv::Point2f point = labelme::to_pixel(pt, mdl.size());
                QPointF pos(point.x, point.y);
                shape->addPoint(pos);
            }
        }
        else
        {
            cv::Point2f p1 = labelme::to_pixel(shp.points.front(), mdl.size());
            cv::Point2f p2 = labelme::to_pixel(shp.points.back(), mdl.size());

            QPointF tl(p1.x, p1.y);
            QPointF br(p2.x, p2.y);
            QPointF tr(br.x(), tl.y());
            QPointF bl(tl.x(), br.y());

            shape->addPoint(tl);
            shape->addPoint(tr);
            shape->addPoint(br);
            shape->addPoint(bl);
        }

        shape->init();
        shapes.push_back(shape);
    }
}

void FileListView::loadAnno(QVector<Drawable*>& shapes)
{
    QModelIndex index = this->currentIndex();
    if (!index.isValid())
        return;

    QStandardItem* item = model_->itemFromIndex(index);
    if (item->checkState() == Qt::Checked)
        loadAnno(item->data(Qt::UserRole).toString(), shapes);
}

void FileListView::checkAnno(QStandardItem* item)
{
    QFileInfo info(item->text());
    QString annoPath = info.path() + "/" + info.completeBaseName() + ".json";
    item->setData(annoPath, Qt::UserRole);
    if (QFile::exists(annoPath))
        item->setCheckState(Qt::Checked);
    else
        item->setCheckState(Qt::Unchecked);
}

void FileListView::moveNext()
{
    QModelIndex current = currentIndex();
    int row = current.row();

    if (row < model_->rowCount() - 1)
    {
        QModelIndex next = model_->index(row + 1, 0);
        setCurrentIndex(next);
        scrollTo(next);
    }
}

void FileListView::movePrev()
{
    QModelIndex current = currentIndex();
    int row = current.row();

    if (row > 0)
    {
        QModelIndex prev = model_->index(row - 1, 0);
        setCurrentIndex(prev);
        scrollTo(prev);
    }
}
