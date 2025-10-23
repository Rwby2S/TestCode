#pragma once

#include <QObject>
#include <QMainWindow>

#include "qtpropertymanager.h"
#include "qtvariantproperty.h"
#include "qttreepropertybrowser.h"

class Person : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName)
    Q_PROPERTY(int age READ age WRITE setAge)
    Q_PROPERTY(bool employed READ isEmployed WRITE setEmployed)

public:
    explicit Person(QObject* parent = nullptr);

    QString name() const;
    void setName(const QString& name);

    int age() const;
    void setAge(int age);

    bool isEmployed() const;
    void setEmployed(bool employed);

private:
    QString m_name;
    int m_age;
    bool m_employed;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

private:
    void setupPropertyBrowser();
    void loadObjectProperties(QObject* object);

    Person* person;
    QtTreePropertyBrowser* propertyBrowser;
    QtVariantPropertyManager* variantManager;
};
