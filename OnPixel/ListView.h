#pragma once

#include <QMouseEvent>
#include <QStandardItem>
#include <QInputDialog>
#include <QColorDialog>
#include <QListWidget>
#include <QDialogButtonBox>
#include <QTextEdit>

#include "Common.h"
#include "Drawable.h"
#include "XProcess.h"

class ShapeListView;
class LabelFactory;
class QtVariantPropertyManager;
class QtTreePropertyBrowser;

// 自定义弹窗对话框
class LabelInputDialog : public QDialog
{
    Q_OBJECT

public:
    inline QString labelName() const { return label_name_edit_->text(); }
    inline QString groupId() const { return group_id_edit_->text(); }
    inline QString description() const { return description_edit_->toPlainText(); }

public:
    explicit LabelInputDialog(const QVector<QString>& labels = QVector<QString>{},
                              QString title = "添加标签",
                              QString text = "Enter Object Label",
                              QWidget* parent = nullptr);

    // 输入后处理
    void postProcess() const;

    // 验证 label 是有效字符串
    void validate();

private:
    QDialogButtonBox* button_box_;
    QLineEdit* label_name_edit_;
    QLineEdit* group_id_edit_;
    QTextEdit* description_edit_;
    QListWidget* label_list_;
};

class LabelListView : public QListView
{
    Q_OBJECT

public:
    // 关联视图
    void setRelatedView(SceneView* view, ShapeListView* shapes);

    // 获取当前所有标签
    QVector<QString> getLabels() const;

    // 添加标签并创建新的形状
    QStandardItem* addLabel(QString text = "");

    // 获取标签对应颜色，如果无标签则创建新的形状并返回新颜色
    QColor updateLabel(const QString& label);

    // 删除当前选中的标签
    void deleteLabel();

    // 清除所有内容
    void clear() const;

public:
    LabelListView(QWidget* parent = nullptr);

private:
    QStandardItemModel* model_;
    LabelFactory* factory_;
};

class ShapeListView : public QListView
{
    Q_OBJECT
public:
    // 关联视图
    void setRelatedView(SceneView* view, LabelListView* labels);

    // 添加新的形状
    QStandardItem* addShape(Drawable* shape);

    // 获取已添加的所有形状
    QVector<Drawable*> getShapes() const;

    // 删除当前选中的形状
    void deleteShape();

    // 清除
    void clear();

public:
    ShapeListView(QWidget* parent = nullptr);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

signals:
    void changedShapeLabel(QStandardItem* item, const QString& label);

private:
    SceneView* view_;
    QStandardItemModel* model_;
    QMap<QStandardItem*, Drawable*> item2shape_;
    QtTreePropertyBrowser* browser_;
    QtVariantPropertyManager* manager_;
};

class FileListView : public QListView
{
    Q_OBJECT

    DEF_PROPERTY(QVariantMap, UserData)

public:
    QVector<Watcher<XProcess>> process_;

    // 关联视图
    void setRelatedView(SceneView* view, LabelListView* labels, ShapeListView* list);

    // 添加标注文件
    void addFile(const QString& filePath, bool open = false);

    // 设置文件夹目录
    void setFolder(const QString& folder, const QString& file = QString{});

    // 获取当前文件路径
    QString fileName() const
    {
        QModelIndex index = this->currentIndex();
        if (!index.isValid())
            return "default";
        QString fullPath = index.data(Qt::UserRole).toString(); // 或其他角色
        QFileInfo info(fullPath);
        return info.baseName();
    }

public:
    FileListView(QWidget* parent = nullptr);

    // 保存当前标注
    void saveAnno(QModelIndex index, const QVector<Drawable*>& shapes, const QString& path = "");

    // 从文件路径加载标注文件
    void loadAnno(const QString& path, QVector<Drawable*>& shapes);

    // 加载当前选中的标注文件
    void loadAnno(QVector<Drawable*>& shapes);

    // 检查当前选中的项是否已存有标注文件
    void checkAnno(QStandardItem* item);

    // 移动到下一项
    void moveNext();

    // 移动到上一项
    void movePrev();

Q_SIGNALS:
    void SaveFinished(const QString& path);
    void CurrentChanged(const QString& path);
    void Loaded(const QVector<XProcess*>& process);

private:
    QStandardItemModel* model_;
    SceneView* view_;
    LabelListView* labels_;
};
