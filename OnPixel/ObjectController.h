#pragma once
#include "qtvariantproperty.h"
#include "qtgroupboxpropertybrowser.h"
#include "qttreepropertybrowser.h"
#include "qtpropertybrowser.h"

class ObjectControllerPrivate;

class ObjectController : public QWidget
{
    Q_OBJECT

public:
    ObjectController(QWidget *parent = 0);
    ~ObjectController();

    void setObject(QObject *object);
    QObject *object() const;

private:
    ObjectControllerPrivate *d_ptr;
    Q_DECLARE_PRIVATE(ObjectController)
    Q_DISABLE_COPY(ObjectController)
    Q_PRIVATE_SLOT(d_func(), void slotValueChanged(QtProperty *, const QVariant &))
};

class ObjectControllerPrivate
{
    ObjectController* q_ptr;
    Q_DECLARE_PUBLIC(ObjectController)
public:
    void addClassProperties(const QMetaObject* metaObject);
    void addChildProperties(const QMetaObject* metaObject, QtProperty* parent, QObject* object = nullptr);
    void updateClassProperties(const QMetaObject* metaObject, bool recursive);
    void saveExpandedState();
    void restoreExpandedState();
    void slotValueChanged(QtProperty* property, const QVariant& value);
    int enumToInt(const QMetaEnum& metaEnum, int enumValue) const;
    int intToEnum(const QMetaEnum& metaEnum, int intValue) const;
    int flagToInt(const QMetaEnum& metaEnum, int flagValue) const;
    int intToFlag(const QMetaEnum& metaEnum, int intValue) const;
    bool isSubValue(int value, int subValue) const;
    bool isPowerOf2(int value) const;

    QObject* m_object;

    QMap<const QMetaObject*, QtProperty*> m_classToProperty;
    QMap<QtProperty*, const QMetaObject*> m_propertyToClass;
    QMap<QtProperty*, int> m_propertyToIndex;
    QMap<const QMetaObject*, QMap<int, QtVariantProperty*>> m_classToIndexToProperty;

    QMap<QtProperty*, bool> m_propertyToExpanded;

    QList<QtProperty*> m_topLevelProperties;

    QtAbstractPropertyBrowser* m_browser;
    QtVariantPropertyManager* m_manager;
    QtVariantPropertyManager* m_readOnlyManager;
};
