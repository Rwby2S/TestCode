#include <QApplication>
#include <QMainWindow>
#include <QTableWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QHeaderView>

class VariableEditor : public QWidget {
    Q_OBJECT

public:
    VariableEditor(QWidget* parent = nullptr) : QWidget(parent) {
        setWindowTitle("用户变量");
        table = new QTableWidget(0, 2, this);
        table->setHorizontalHeaderLabels({ "Name", "Value" });
        table->horizontalHeader()->setStretchLastSection(true);

        QPushButton* addBtn = new QPushButton("添加变量");
        QPushButton* delBtn = new QPushButton("删除变量");
        QPushButton* saveBtn = new QPushButton("保存 JSON");
        QPushButton* loadBtn = new QPushButton("加载 JSON");

        auto* layout = new QVBoxLayout(this);
        layout->addWidget(table);
        layout->addWidget(addBtn);
        layout->addWidget(delBtn);
        layout->addWidget(saveBtn);
        layout->addWidget(loadBtn);

        connect(addBtn, &QPushButton::clicked, this, &VariableEditor::addVariable);
        connect(delBtn, &QPushButton::clicked, this, &VariableEditor::removeVariable);
        connect(saveBtn, &QPushButton::clicked, this, &VariableEditor::saveJson);
        connect(loadBtn, &QPushButton::clicked, this, &VariableEditor::loadJson);
    }

private slots:
    void addVariable() {
        int row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, 0, new QTableWidgetItem("var" + QString::number(row)));
        table->setItem(row, 1, new QTableWidgetItem("0"));
    }

    void removeVariable() {
        int row = table->currentRow();
        if (row >= 0) {
            table->removeRow(row);
        }
    }

    void saveJson() {
        QJsonObject obj;
        for (int i = 0; i < table->rowCount(); ++i) {
            QString key = table->item(i, 0)->text();
            QString val = table->item(i, 1)->text();
            obj[key] = val;
            qInfo() << key << val;
        }
    }

    void loadJson() {
    }

private:
    QTableWidget* table;
};


int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    VariableEditor* editor = new VariableEditor;
    editor->resize(400, 300);
    editor->show();
    return app.exec();
}

#include "main.moc"
