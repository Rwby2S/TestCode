#pragma once

#include <QTime>
#include <QHeaderView>
#include <QComboBox>

#include <QWidget>
#include <QVariantMap>
#include <QTreeWidget>
#include <QTableWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QCloseEvent>

#include "XAlgorithm.h"
#include "ObjectController.h"
#include "utils/blobs.h"

class VariablePanel : public QTreeWidget
{
    Q_OBJECT
public:
    explicit VariablePanel(QWidget* parent = nullptr);
    void setVariantMap(const QVariantMap& map);

signals:
    void variableSelected(const QString& key, const QVariant& value);
};

inline VariablePanel::VariablePanel(QWidget* parent) :
    QTreeWidget(parent)
{
    setColumnCount(2);
    setHeaderLabels(QStringList() << "节点"
                                  << "内容");
    setSelectionMode(ExtendedSelection);
    setEditTriggers(NoEditTriggers);
    setExpandsOnDoubleClick(true);
    setAlternatingRowColors(true);

    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        QString key = item->text(0);
        QVariant value = item->data(0, Qt::UserRole);
        if (value.canConvert<ShapeT>())
        {
            const auto& shape = value.value<ShapeT>();
            ShapeWrapper* wrapper = new ShapeWrapper(shape, this);
            emit variableSelected(key, QVariant::fromValue(wrapper));
        }
        else if (value.canConvert<cv::Mat>())
            emit variableSelected(key, value);
    });
}

inline QString matTypeToString(int type)
{
    int depth = type & CV_MAT_DEPTH_MASK;
    int chans = 1 + (type >> CV_CN_SHIFT);

    const char* depthStr = "";
    switch (depth)
    {
    case CV_8U:
        depthStr = "8U";
        break;
    case CV_8S:
        depthStr = "8S";
        break;
    case CV_16U:
        depthStr = "16U";
        break;
    case CV_16S:
        depthStr = "16S";
        break;
    case CV_32S:
        depthStr = "32S";
        break;
    case CV_32F:
        depthStr = "32F";
        break;
    case CV_64F:
        depthStr = "64F";
        break;
    default:
        depthStr = "User";
        break;
    }

    return QString("CV_%1C%2").arg(depthStr).arg(chans);
}

inline QString variantSummary(const QVariant& value, int depth = 0)
{
    if (depth > 5) // 防止无限递归
        return "<too deep>";

    if (value.canConvert<cv::Mat>())
    {
        const cv::Mat mat = value.value<cv::Mat>();
        return QString("cv::Mat(%1x%2, %3)")
            .arg(mat.rows)
            .arg(mat.cols)
            .arg(matTypeToString(mat.type()));
    }
    else if (value.canConvert<ShapeT>())
    {
        const auto& shape = value.value<ShapeT>();
        cv::Point2d centriod = shape.getCentroid();
        return QString("Shape([%1,%2], area:%3)")
            .arg(cv::saturate_cast<int>(centriod.x))
            .arg(cv::saturate_cast<int>(centriod.y))
            .arg(shape.getArea());
    }

    switch (value.type())
    {
    case QMetaType::QVariantMap:
        return QString("{%1}").arg(value.toMap().size());
    case QMetaType::QVariantList:
        return QString("[%1]").arg(value.toList().size());
    case QMetaType::QDateTime:
        return value.toDateTime().toString(Qt::ISODate);
    case QMetaType::QDate:
        return value.toDate().toString(Qt::ISODate);
    case QMetaType::QTime:
        return value.toTime().toString(Qt::ISODate);
    default:
        return value.toString();
    }
}

static void addNode(QTreeWidgetItem* parent, const QString& key, const QVariant& value, int depth = 0)
{
    QTreeWidgetItem* item = new QTreeWidgetItem();
    item->setText(0, key);
    item->setText(1, variantSummary(value));
    item->setData(0, Qt::UserRole, value);

    parent->addChild(item);

    if (depth > 5)
        return;

    if (value.type() == QMetaType::QVariantMap)
    {
        const QVariantMap map = value.toMap();
        for (auto it = map.begin(); it != map.end(); ++it)
        {
            addNode(item, it.key(), it.value(), depth + 1);
        }
    }
    else if (value.type() == QMetaType::QVariantList)
    {
        const QVariantList list = value.toList();
        for (int i = 0; i < list.size(); ++i)
        {
            addNode(item, QString("[%1]").arg(i), list[i], depth + 1);
        }
    }
}

inline void VariablePanel::setVariantMap(const QVariantMap& map)
{
    clear();
    for (auto it = map.begin(); it != map.end(); ++it)
        addNode(invisibleRootItem(), it.key(), it.value());
    expandAll(); // 可选：初始时展开全部
}

class VariableEditor : public QWidget
{
    Q_OBJECT

public:
    VariableEditor(QWidget* parent = nullptr) :
        QWidget(parent)
    {
        setWindowTitle("用户变量");
        this->resize(600, 400);

        table = new QTableWidget(0, 3, this);
        table->setHorizontalHeaderLabels({ "Name", "Type", "Value" });
        table->horizontalHeader()->setStretchLastSection(true);
        table->adjustSize();

        QPushButton* addBtn = new QPushButton("添加变量");
        QPushButton* delBtn = new QPushButton("删除变量");

        auto* layout = new QVBoxLayout(this);
        layout->addWidget(table);
        layout->addWidget(addBtn);
        layout->addWidget(delBtn);

        connect(addBtn, &QPushButton::clicked, this, &VariableEditor::addVariable);
        connect(delBtn, &QPushButton::clicked, this, &VariableEditor::removeVariable);
    }

    QVariantMap dump() const
    {
        QVariantMap map;
        for (int i = 0; i < table->rowCount(); ++i)
        {
            QString key = table->item(i, 0)->text();
            QString val = table->item(i, 1)->text();
            map[key] = val;
        }

        return map;
    }

    void parse(const QVariantMap& userdata)
    {
        table->setRowCount(0); // 重置行数
        int row = 0;

        for (auto it = userdata.begin(); it != userdata.end(); it++)
        {
            if (it.key().startsWith("__") && it.key().endsWith("__"))
                continue;

            table->insertRow(row);

            // Name 列
            table->setItem(row, 0, new QTableWidgetItem(it.key()));

            // Value 列，初始为 int 0
            QTableWidgetItem* valItem = new QTableWidgetItem();
            valItem->setData(Qt::EditRole, it.value()); // 保留类型
            table->setItem(row, 2, valItem);

            // Type 列，使用下拉框
            QComboBox* typeBox = new QComboBox();
            typeBox->addItems({ "int", "double", "string", "bool" });

            int typeId = it.value().type();
            int index = 2; // 默认 string
            switch (typeId)
            {
            case QMetaType::Int:
            case QMetaType::LongLong:
            case QMetaType::UInt:
            case QMetaType::ULongLong:
                index = 0; // int
                break;
            case QMetaType::Double:
                index = 1; // double
                break;
            case QMetaType::Bool:
                index = 3; // bool
                break;
            case QMetaType::QString:
                index = 2; // string
                break;
            default:
                index = 2; // 兜底 string
                break;
            }

            typeBox->setCurrentIndex(index);
            table->setCellWidget(row, 1, typeBox);
            row++;
        }
    }

signals:
    void changedVaraibles(const QVariantMap& userdata);

protected:
    void closeEvent(QCloseEvent* event) override
    {
        QVariantMap map;
        for (int row = 0; row < table->rowCount(); ++row)
        {
            QString key = table->item(row, 0)->text();
            QString valStr = table->item(row, 2)->text();
            QComboBox* typeBox = qobject_cast<QComboBox*>(table->cellWidget(row, 1));
            QString type = typeBox->currentText();

            QVariant value;
            if (type == "int")
                value = valStr.toInt();
            else if (type == "double")
                value = valStr.toDouble();
            else if (type == "bool")
                value = (valStr.toLower() == "true");
            else
                value = valStr;

            map[key] = value;
        }
        emit changedVaraibles(map);
        this->hide(); // 只隐藏，不销毁
        event->ignore(); // 阻止真正的关闭
    }

private slots:
    void addVariable()
    {
        int row = table->rowCount();
        table->insertRow(row);

        // Name 列
        table->setItem(row, 0, new QTableWidgetItem("var" + QString::number(row)));

        // Value 列，初始为 int 0
        QTableWidgetItem* valItem = new QTableWidgetItem();
        valItem->setData(Qt::EditRole, QString("0")); // 保留类型
        table->setItem(row, 2, valItem);

        // Type 列，使用下拉框
        QComboBox* typeBox = new QComboBox();
        typeBox->addItems({ "int", "double", "string", "bool" });
        typeBox->setCurrentIndex(2); // 默认 int
        table->setCellWidget(row, 1, typeBox);
    }

    void removeVariable()
    {
        int row = table->currentRow();
        if (row >= 0)
        {
            table->removeRow(row);
        }
    }

private:
    QTableWidget* table;
};
