// Copyright (C) 2013 Digia Plc and/or its subsidiary(-ies).
// SPDX-License-Identifier: BSD-3-Clause

#include <QMetaObject>
#include <QMetaProperty>
#include <QVBoxLayout>
#include "ObjectController.h"
#include "XAlgorithm.h"
#include "XProcess.h"

int ObjectControllerPrivate::enumToInt(const QMetaEnum& metaEnum, int enumValue) const
{
    QMap<int, int> valueMap; // dont show multiple enum values which have the same values
    int pos = 0;
    for (int i = 0; i < metaEnum.keyCount(); i++)
    {
        int value = metaEnum.value(i);
        if (!valueMap.contains(value))
        {
            if (value == enumValue)
                return pos;
            valueMap[value] = pos++;
        }
    }
    return -1;
}

int ObjectControllerPrivate::intToEnum(const QMetaEnum& metaEnum, int intValue) const
{
    QMap<int, bool> valueMap; // dont show multiple enum values which have the same values
    QList<int> values;
    for (int i = 0; i < metaEnum.keyCount(); i++)
    {
        int value = metaEnum.value(i);
        if (!valueMap.contains(value))
        {
            valueMap[value] = true;
            values.append(value);
        }
    }
    if (intValue >= values.count())
        return -1;
    return values.at(intValue);
}

bool ObjectControllerPrivate::isSubValue(int value, int subValue) const
{
    if (value == subValue)
        return true;
    int i = 0;
    while (subValue)
    {
        if (!(value & (1 << i)))
        {
            if (subValue & 1)
                return false;
        }
        i++;
        subValue = subValue >> 1;
    }
    return true;
}

bool ObjectControllerPrivate::isPowerOf2(int value) const
{
    while (value)
    {
        if (value & 1)
        {
            return value == 1;
        }
        value = value >> 1;
    }
    return false;
}

int ObjectControllerPrivate::flagToInt(const QMetaEnum& metaEnum, int flagValue) const
{
    if (!flagValue)
        return 0;
    int intValue = 0;
    QMap<int, int> valueMap; // dont show multiple enum values which have the same values
    int pos = 0;
    for (int i = 0; i < metaEnum.keyCount(); i++)
    {
        int value = metaEnum.value(i);
        if (!valueMap.contains(value) && isPowerOf2(value))
        {
            if (isSubValue(flagValue, value))
                intValue |= (1 << pos);
            valueMap[value] = pos++;
        }
    }
    return intValue;
}

int ObjectControllerPrivate::intToFlag(const QMetaEnum& metaEnum, int intValue) const
{
    QMap<int, bool> valueMap; // dont show multiple enum values which have the same values
    QList<int> values;
    for (int i = 0; i < metaEnum.keyCount(); i++)
    {
        int value = metaEnum.value(i);
        if (!valueMap.contains(value) && isPowerOf2(value))
        {
            valueMap[value] = true;
            values.append(value);
        }
    }
    int flagValue = 0;
    int temp = intValue;
    int i = 0;
    while (temp)
    {
        if (i >= values.count())
            return -1;
        if (temp & 1)
            flagValue |= values.at(i);
        i++;
        temp = temp >> 1;
    }
    return flagValue;
}

template<typename T>
QObject* handleMetaProperty(QtVariantPropertyManager* manager,
                            QtVariantProperty* parentProperty,
                            const QMetaProperty& metaProperty,
                            QObject* object)
{
    QString propName = QString::fromLatin1(metaProperty.name());

    auto subProperty = manager->addProperty(QtVariantPropertyManager::enumTypeId(), propName);
    QStringList enumNames = MetaPtr<T>::keys();
    const QMetaObject* metaObj = nullptr;
    auto metaPtr = metaProperty.read(object).value<MetaPtr<T>>();

    // 如果 T 是普通对象（未注册工厂函数）
    if (!enumNames.isEmpty())
    {
        enumNames.push_front("None");
        subProperty->setAttribute("enumNames", enumNames);
        subProperty->setValue(MetaPtr<T>::indexOfType(metaPtr));
        parentProperty->addSubProperty(subProperty);
    }

    QObject* childObject = metaPtr.get();
    return childObject;
}

void ObjectControllerPrivate::updateClassProperties(const QMetaObject* metaObject, bool recursive)
{
    if (!metaObject)
        return;

    if (recursive)
        updateClassProperties(metaObject->superClass(), recursive);

    QtProperty* classProperty = m_classToProperty.value(metaObject);
    if (!classProperty)
        return;

    for (int idx = metaObject->propertyOffset(); idx < metaObject->propertyCount(); idx++)
    {
        QMetaProperty metaProperty = metaObject->property(idx);
        if (metaProperty.isReadable())
        {
            if (m_classToIndexToProperty.contains(metaObject) && m_classToIndexToProperty[metaObject].contains(idx))
            {
                QtVariantProperty* subProperty = m_classToIndexToProperty[metaObject][idx];
                if (!subProperty)
                    continue;

                QString propName = metaProperty.typeName();
                int type = metaProperty.userType();

                if (metaProperty.isEnumType())
                {
                    if (metaProperty.isFlagType())
                        subProperty->setValue(flagToInt(metaProperty.enumerator(), metaProperty.read(m_object).toInt()));
                    else
                        subProperty->setValue(enumToInt(metaProperty.enumerator(), metaProperty.read(m_object).toInt()));
                }
                else if (propName.startsWith("MetaPtr<XAlgorithm>") && type >= QVariant::UserType)
                {
                    auto algo = metaProperty.read(m_object).value<MetaPtr<XAlgorithm>>();
                    subProperty->setValue(MetaPtr<XAlgorithm>::indexOfType(algo));
                    auto meta = algo ? algo->metaObject() : nullptr;
                    addChildProperties(meta, subProperty, algo.get());
                }
                else if (propName.startsWith("Watcher<XAlgorithm>") && type >= QVariant::UserType)
                {
                    auto watcher = metaProperty.read(m_object).value<Watcher<XAlgorithm>>();
                    subProperty->setValue(watcher.typeName());
                    auto meta = watcher ? watcher.lock()->metaObject() : nullptr;
                    addChildProperties(meta, subProperty, watcher.get());
                }
                else
                {
                    subProperty->setValue(metaProperty.read(m_object));
                }
            }
        }
    }
}

void ObjectControllerPrivate::addClassProperties(const QMetaObject* metaObject)
{
    if (!metaObject)
        return;

    // 不载入父类的属性
    // addClassProperties(metaObject->superClass());

    QtProperty* classProperty = m_classToProperty.value(metaObject);
    if (!classProperty)
    {
        QString className = QLatin1String(metaObject->className());
        classProperty = m_manager->addProperty(QtVariantPropertyManager::groupTypeId(), className);
        m_classToProperty[metaObject] = classProperty;
        m_propertyToClass[classProperty] = metaObject;

        for (int idx = metaObject->propertyOffset(); idx < metaObject->propertyCount(); idx++)
        {
            QMetaProperty metaProperty = metaObject->property(idx);
            int type = metaProperty.userType();
            QMetaType::TypeFlags flags = QMetaType::typeFlags(type);
            QString propName = metaProperty.typeName();

            QtVariantProperty* subProperty = 0;
            if (!metaProperty.isReadable())
            {
                subProperty = m_readOnlyManager->addProperty(QVariant::String, QLatin1String(metaProperty.name()));
                subProperty->setValue(QLatin1String("< Non Readable >"));
            }
            else if (propName.startsWith("MetaPtr<XAlgorithm>") && type >= QVariant::UserType)
            {
                subProperty = m_manager->addProperty(QtVariantPropertyManager::enumTypeId(), QLatin1String(metaProperty.name()));
                QStringList enumNames = MetaPtr<XAlgorithm>::keys();
                enumNames.push_front("None");
                subProperty->setAttribute(QLatin1String("enumNames"), enumNames);

                auto metaPtr = metaProperty.read(m_object).value<MetaPtr<XAlgorithm>>();
                subProperty->setValue(MetaPtr<XAlgorithm>::indexOfType(metaPtr));

                auto object = metaPtr.get();
                auto meta = object ? object->metaObject() : nullptr;
                addChildProperties(meta, subProperty, object);
            }
            else if (propName.startsWith("Watcher<XAlgorithm>") && type >= QVariant::UserType)
            {
                auto watcher = metaProperty.read(m_object).value<Watcher<XAlgorithm>>();
                subProperty = m_readOnlyManager->addProperty(QVariant::String, QLatin1String(metaProperty.name()));
                subProperty->setValue(watcher.typeName());

                auto object = watcher.get();
                auto meta = object ? object->metaObject() : nullptr;
                addChildProperties(meta, subProperty, object);
            }
            else if (metaProperty.isEnumType())
            {
                if (metaProperty.isFlagType())
                {
                    subProperty = m_manager->addProperty(QtVariantPropertyManager::flagTypeId(), QLatin1String(metaProperty.name()));
                    QMetaEnum metaEnum = metaProperty.enumerator();
                    QMap<int, bool> valueMap;
                    QStringList flagNames;
                    for (int i = 0; i < metaEnum.keyCount(); i++)
                    {
                        int value = metaEnum.value(i);
                        if (!valueMap.contains(value) && isPowerOf2(value))
                        {
                            valueMap[value] = true;
                            flagNames.append(QLatin1String(metaEnum.key(i)));
                        }
                        subProperty->setAttribute(QLatin1String("flagNames"), flagNames);
                        subProperty->setValue(flagToInt(metaEnum, metaProperty.read(m_object).toInt()));
                    }
                }
                else
                {
                    subProperty = m_manager->addProperty(QtVariantPropertyManager::enumTypeId(), QLatin1String(metaProperty.name()));
                    QMetaEnum metaEnum = metaProperty.enumerator();
                    QMap<int, bool> valueMap; // dont show multiple enum values which have the same values
                    QStringList enumNames;
                    for (int i = 0; i < metaEnum.keyCount(); i++)
                    {
                        int value = metaEnum.value(i);
                        if (!valueMap.contains(value))
                        {
                            valueMap[value] = true;
                            enumNames.append(QLatin1String(metaEnum.key(i)));
                        }
                    }
                    subProperty->setAttribute(QLatin1String("enumNames"), enumNames);
                    subProperty->setValue(enumToInt(metaEnum, metaProperty.read(m_object).toInt()));
                }
            }
            else if (m_manager->isPropertyTypeSupported(type))
            {
                if (!metaProperty.isWritable() || metaProperty.isConstant() || !metaProperty.isDesignable())
                    subProperty = m_readOnlyManager->addProperty(type, QLatin1String(metaProperty.name()) /*+ QLatin1String(" (Non Writable)")*/);
                //if (!metaProperty.isDesignable())
                //    subProperty = m_readOnlyManager->addProperty(type, QLatin1String(metaProperty.name()) /*+ QLatin1String(" (Non Designable)")*/);
                else
                    subProperty = m_manager->addProperty(type, QLatin1String(metaProperty.name()));
                subProperty->setValue(metaProperty.read(m_object));
            }
            else
            {
                // 不处理无法解析的属性
                //subProperty = m_readOnlyManager->addProperty(QVariant::String, QLatin1String(metaProperty.name()));
                //subProperty->setValue(QLatin1String("< Unknown Type >"));
                //subProperty->setEnabled(false);
            }

            // 处理 INFO 信息
            char key[64] = "__";
            snprintf(key, sizeof(key), "__%s__", metaProperty.name());
            QVariant info = m_object->property(key);
            if (!info.isNull())
            {
                const QStringList entries = info.toString().split(';', Qt::SkipEmptyParts);

                for (const QString& entry : entries)
                {
                    const QStringList pair = entry.split('=', Qt::SkipEmptyParts);
                    if (pair.size() != 2)
                        continue;

                    QString key = pair[0].trimmed();
                    QString value = pair[1].trimmed();

                    // 映射：min → minimum，max → maximum 等
                    if (key == "min")
                        key = "minimum";

                    if (key == "max")
                        key = "maximum";

                    // 尝试转为 int / double / bool / string
                    bool flag = false;
                    int intVal = value.toInt(&flag);
                    if (flag)
                    {
                        subProperty->setAttribute(key, intVal);
                        continue;
                    }

                    double dblVal = value.toDouble(&flag);
                    if (flag)
                    {
                        subProperty->setAttribute(key, dblVal);
                        continue;
                    }

                    if (value == "true" || value == "false")
                    {
                        subProperty->setAttribute(key, value == "true");
                        continue;
                    }

                    if (key == "alias")
                    {
                        subProperty->setPropertyName(value);
                        continue;
                    }

                    subProperty->setAttribute(key, value);
                }
            }

            classProperty->addSubProperty(subProperty);
            m_propertyToIndex[subProperty] = idx;
            m_classToIndexToProperty[metaObject][idx] = subProperty;
        }
    }
    else
    {
        updateClassProperties(metaObject, false);
    }

    m_topLevelProperties.append(classProperty);
    m_browser->addProperty(classProperty);
}

void ObjectControllerPrivate::addChildProperties(const QMetaObject* metaObject, QtProperty* parent, QObject* object)
{
    // 清理旧属性
    const QList<QtProperty*> children = parent->subProperties();
    for (QtProperty* child : children)
        parent->removeSubProperty(child);

    if (!metaObject)
        return;

    // 不载入父类的属性
    // addClassProperties(metaObject->superClass());

    for (int idx = metaObject->propertyOffset(); idx < metaObject->propertyCount(); idx++)
    {
        QMetaProperty metaProperty = metaObject->property(idx);
        int type = metaProperty.userType();
        QMetaType::TypeFlags flags = QMetaType::typeFlags(type);
        QString propName = metaProperty.typeName();

        QtVariantProperty* subProperty = 0;
        if (!metaProperty.isReadable())
        {
            subProperty = m_readOnlyManager->addProperty(QVariant::String, QLatin1String(metaProperty.name()));
            subProperty->setValue(QLatin1String("< Non Readable >"));
        }
        else if (metaProperty.isEnumType())
        {
            if (metaProperty.isFlagType())
            {
                subProperty = m_manager->addProperty(QtVariantPropertyManager::flagTypeId(), QLatin1String(metaProperty.name()));
                QMetaEnum metaEnum = metaProperty.enumerator();
                QMap<int, bool> valueMap;
                QStringList flagNames;
                for (int i = 0; i < metaEnum.keyCount(); i++)
                {
                    int value = metaEnum.value(i);
                    if (!valueMap.contains(value) && isPowerOf2(value))
                    {
                        valueMap[value] = true;
                        flagNames.append(QLatin1String(metaEnum.key(i)));
                    }
                    subProperty->setAttribute(QLatin1String("flagNames"), flagNames);
                    subProperty->setValue(flagToInt(metaEnum, metaProperty.read(object).toInt()));
                }
            }
            else
            {
                subProperty = m_manager->addProperty(QtVariantPropertyManager::enumTypeId(), QLatin1String(metaProperty.name()));
                QMetaEnum metaEnum = metaProperty.enumerator();
                QMap<int, bool> valueMap; // dont show multiple enum values which have the same values
                QStringList enumNames;
                for (int i = 0; i < metaEnum.keyCount(); i++)
                {
                    int value = metaEnum.value(i);
                    if (!valueMap.contains(value))
                    {
                        valueMap[value] = true;
                        enumNames.append(QLatin1String(metaEnum.key(i)));
                    }
                }
                subProperty->setAttribute(QLatin1String("enumNames"), enumNames);
                subProperty->setValue(enumToInt(metaEnum, metaProperty.read(object).toInt()));
            }
        }
        else if (m_manager->isPropertyTypeSupported(type))
        {
            if (!metaProperty.isWritable())
                subProperty = m_readOnlyManager->addProperty(type, QLatin1String(metaProperty.name()) /*+ QLatin1String(" (Non Writable)")*/);
            if (!metaProperty.isDesignable())
                subProperty = m_readOnlyManager->addProperty(type, QLatin1String(metaProperty.name()) /*+ QLatin1String(" (Non Designable)")*/);
            else
                subProperty = m_manager->addProperty(type, QLatin1String(metaProperty.name()));
            subProperty->setValue(metaProperty.read(object));
        }
        else
        {
            // 不处理无法解析的属性
            //subProperty = m_readOnlyManager->addProperty(QVariant::String, QLatin1String(metaProperty.name()));
            //subProperty->setValue(QLatin1String("< Unknown Type >"));
            //subProperty->setEnabled(false);
        }

        // 处理 INFO 信息
        char key[64] = "__";
        snprintf(key, sizeof(key), "__%s__", metaProperty.name());
        QVariant info = object->property(key);
        if (!info.isNull())
        {
            const QStringList entries = info.toString().split(';', Qt::SkipEmptyParts);

            for (const QString& entry : entries)
            {
                const QStringList pair = entry.split('=', Qt::SkipEmptyParts);
                if (pair.size() != 2)
                    continue;

                QString key = pair[0].trimmed();
                QString value = pair[1].trimmed();

                // 映射：min → minimum，max → maximum 等
                if (key == "min")
                    key = "minimum";

                if (key == "max")
                    key = "maximum";

                // 尝试转为 int / double / bool / string
                bool flag = false;
                int intVal = value.toInt(&flag);
                if (flag)
                {
                    subProperty->setAttribute(key, intVal);
                    continue;
                }

                double dblVal = value.toDouble(&flag);
                if (flag)
                {
                    subProperty->setAttribute(key, dblVal);
                    continue;
                }

                if (value == "true" || value == "false")
                {
                    subProperty->setAttribute(key, value == "true");
                    continue;
                }

                if (key == "alias")
                {
                    subProperty->setPropertyName(value);
                    continue;
                }

                subProperty->setAttribute(key, value);
            }
        }

        parent->addSubProperty(subProperty);
        QObject::connect(m_manager, &QtVariantPropertyManager::valueChanged, [subProperty, object, name = QString(metaProperty.name())](QtProperty* p, const QVariant& v) {
            if (p != subProperty)
                return;
            object->setProperty(name.toUtf8(), v);
        });
    }
}

void ObjectControllerPrivate::saveExpandedState()
{
}

void ObjectControllerPrivate::restoreExpandedState()
{
}

void ObjectControllerPrivate::slotValueChanged(QtProperty* property, const QVariant& value)
{
    if (!m_propertyToIndex.contains(property))
        return;

    int idx = m_propertyToIndex.value(property);

    const QMetaObject* metaObject = m_object->metaObject();
    QMetaProperty metaProperty = metaObject->property(idx);
    QString propName = metaProperty.typeName();
    int type = metaProperty.userType();

    if (metaProperty.isEnumType())
    {
        if (metaProperty.isFlagType())
            metaProperty.write(m_object, intToFlag(metaProperty.enumerator(), value.toInt()));
        else
            metaProperty.write(m_object, intToEnum(metaProperty.enumerator(), value.toInt()));
    }
    else if (propName.startsWith("MetaPtr<XAlgorithm>") && type >= QVariant::UserType)
    {
        int idx = value.toInt();

        auto algo = metaProperty.read(m_object).value<MetaPtr<XAlgorithm>>();
        int current = MetaPtr<XAlgorithm>::indexOfType(algo);

        if (idx == 0)
        {
            auto metaPtr = MetaPtr<XAlgorithm>();
            metaProperty.write(m_object, QVariant::fromValue(metaPtr));
            addChildProperties(nullptr, property, metaPtr.get());
        }
        else if (idx != current)
        {
            QString key = MetaPtr<XAlgorithm>::keys()[idx - 1];
            auto algo = MetaPtr<XAlgorithm>::Create(key, m_object);

            if (algo)
            {
                metaProperty.write(m_object, QVariant::fromValue(algo));
                addChildProperties(algo->metaObject(), property, algo.get());
            }
        }
    }
    else
    {
        metaProperty.write(m_object, value);
    }

    updateClassProperties(metaObject, true);
}

///////////////////

ObjectController::ObjectController(QWidget* parent) :
    QWidget(parent)
{
    d_ptr = new ObjectControllerPrivate;
    d_ptr->q_ptr = this;
    d_ptr->m_object = 0;

    QtTreePropertyBrowser* browser = new QtTreePropertyBrowser(this);
    browser->setRootIsDecorated(false);
    d_ptr->m_browser = browser;
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setMargin(0);
    layout->addWidget(d_ptr->m_browser);

    d_ptr->m_readOnlyManager = new QtVariantPropertyManager(this);
    d_ptr->m_manager = new QtVariantPropertyManager(this);
    QtVariantEditorFactory* factory = new QtVariantEditorFactory(this);
    d_ptr->m_browser->setFactoryForManager(d_ptr->m_manager, factory);

    connect(d_ptr->m_manager, SIGNAL(valueChanged(QtProperty*, const QVariant&)), this, SLOT(slotValueChanged(QtProperty*, const QVariant&)));
}

ObjectController::~ObjectController()
{
    delete d_ptr;
}

void ObjectController::setObject(QObject* object)
{
    if (d_ptr->m_object == object)
        return;

    if (d_ptr->m_object)
    {
        d_ptr->saveExpandedState();
        QListIterator<QtProperty*> it(d_ptr->m_topLevelProperties);
        while (it.hasNext())
        {
            d_ptr->m_browser->removeProperty(it.next());
        }
        d_ptr->m_topLevelProperties.clear();
    }

    d_ptr->m_object = object;

    if (!d_ptr->m_object)
        return;

    d_ptr->addClassProperties(d_ptr->m_object->metaObject());
    d_ptr->restoreExpandedState();
}

QObject* ObjectController::object() const
{
    return d_ptr->m_object;
}
