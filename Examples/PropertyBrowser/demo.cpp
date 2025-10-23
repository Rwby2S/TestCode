#include "demo.h"

#include <QVBoxLayout>
#include <QMetaProperty>

Person::Person(QObject* parent) :
    QObject(parent), m_age(0), m_employed(false) {}

QString Person::name() const { return m_name; }
void Person::setName(const QString& name) { m_name = name; }

int Person::age() const { return m_age; }
void Person::setAge(int age) { m_age = age; }

bool Person::isEmployed() const { return m_employed; }
void Person::setEmployed(bool employed) { m_employed = employed; }

MainWindow::MainWindow(QWidget* parent) :
    QMainWindow(parent), person(new Person(this))
{
    person->setName("Alice");
    person->setAge(28);
    person->setEmployed(true);

    setupPropertyBrowser();
    loadObjectProperties(person);
}

MainWindow::~MainWindow() {}

void MainWindow::setupPropertyBrowser()
{
    variantManager = new QtVariantPropertyManager(this);
    QtVariantEditorFactory* factory = new QtVariantEditorFactory(this);
    propertyBrowser = new QtTreePropertyBrowser(this);
    propertyBrowser->setFactoryForManager(variantManager, factory);
    propertyBrowser->setPropertiesWithoutValueMarked(true);

    QWidget* central = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(central);
    layout->addWidget(propertyBrowser);
    setCentralWidget(central);

    connect(variantManager, &QtVariantPropertyManager::valueChanged, this, [=](QtProperty* prop, const QVariant& value) {
        const QString name = prop->propertyName();
        person->setProperty(name.toUtf8(), value);
    });
}

void MainWindow::loadObjectProperties(QObject* object)
{
    const QMetaObject* meta = object->metaObject();
    for (int i = 0; i < meta->propertyCount(); ++i)
    {
        QMetaProperty prop = meta->property(i);
        if (!prop.isReadable())
            continue;

        QVariant value = object->property(prop.name());
        QtVariantProperty* item = variantManager->addProperty(value.type(), prop.name());
        item->setValue(value);
        propertyBrowser->addProperty(item);
    }
}
