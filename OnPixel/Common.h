#pragma once

#ifndef BUILD_STATIC
#if defined(ONPIXEL_LIB)
#define ONPIXEL_EXPORT Q_DECL_EXPORT
#else
#define ONPIXEL_EXPORT Q_DECL_IMPORT
#endif
#else
#define ONPIXEL_EXPORT
#endif

#include <QtGlobal>
#include <QtCore>

#define DEF_PROPERTY(type, name)                                                               \
    Q_PROPERTY(type name READ get##name WRITE set##name NOTIFY changed##name DESIGNABLE false) \
private:                                                                                       \
    type m_##name;                                                                             \
                                                                                               \
public:                                                                                        \
    type get##name() const                                                                     \
    {                                                                                          \
        return m_##name;                                                                       \
    }                                                                                          \
    void set##name(const type& value)                                                          \
    {                                                                                          \
        if (m_##name != value)                                                                 \
        {                                                                                      \
            m_##name = value;                                                                  \
            emit changed##name(m_##name);                                                      \
        }                                                                                      \
    }                                                                                          \
Q_SIGNALS:                                                                                     \
    void changed##name(const type& val);                                                       \
                                                                                               \
private:

#define DEF_SIGNED_PROPERTY(type, name)                                                       \
    Q_PROPERTY(type name READ get##name WRITE set##name NOTIFY changed##name DESIGNABLE true) \
private:                                                                                      \
    type m_##name;                                                                            \
                                                                                              \
public:                                                                                       \
    type get##name() const                                                                    \
    {                                                                                         \
        return m_##name;                                                                      \
    }                                                                                         \
    void set##name(const type& value)                                                         \
    {                                                                                         \
        if (m_##name != value)                                                                \
        {                                                                                     \
            m_##name = value;                                                                 \
            emit changed##name(m_##name);                                                     \
        }                                                                                     \
    }                                                                                         \
Q_SIGNALS:                                                                                    \
    void changed##name(const type& val);                                                      \
                                                                                              \
private:

struct __meta_register
{
    __meta_register(QObject* obj, const char* propName, const char* metaStr)
    {
        if (obj->setProperty(propName, metaStr))
            qDebug() << propName << "已注册:" << metaStr;
    }
};

#define DEF_SIGNED_PROPERTY_WITH_META(type, name, meta)                                       \
    Q_PROPERTY(type name READ get##name WRITE set##name NOTIFY changed##name DESIGNABLE true) \
private:                                                                                      \
    type m_##name;                                                                            \
    __meta_register _reg##name{ this, "__" #name "__", meta };                                \
                                                                                              \
public:                                                                                       \
    type get##name() const                                                                    \
    {                                                                                         \
        return m_##name;                                                                      \
    }                                                                                         \
    void set##name(const type& value)                                                         \
    {                                                                                         \
        if (m_##name != value)                                                                \
        {                                                                                     \
            m_##name = value;                                                                 \
            emit changed##name(m_##name);                                                     \
        }                                                                                     \
    }                                                                                         \
Q_SIGNALS:                                                                                    \
    void changed##name(const type& val);                                                      \
                                                                                              \
private:

#define DEF_SIGNED_PROPERTY_WITH_ALIAS(type, name, alias) \
    DEF_SIGNED_PROPERTY_WITH_META(type, name, "alias=" alias)

#define DEF_SIGNED_PROPERTY_WITHOUT_SETTER(type, name)                                        \
    Q_PROPERTY(type name READ get##name WRITE set##name NOTIFY changed##name DESIGNABLE true) \
private:                                                                                      \
    type m_##name;                                                                            \
                                                                                              \
public:                                                                                       \
    type get##name() const                                                                    \
    {                                                                                         \
        return m_##name;                                                                      \
    }                                                                                         \
Q_SIGNALS:                                                                                    \
    void changed##name(const type& val);                                                      \
                                                                                              \
private:

#define DEF_PROPERTY_WITHOUT_SETTER(type, name)                                                \
    Q_PROPERTY(type name READ get##name WRITE set##name NOTIFY changed##name DESIGNABLE false) \
private:                                                                                       \
    type m_##name;                                                                             \
                                                                                               \
public:                                                                                        \
    type get##name() const                                                                     \
    {                                                                                          \
        return m_##name;                                                                       \
    }                                                                                          \
Q_SIGNALS:                                                                                     \
    void changed##name(type val);                                                              \
                                                                                               \
private:

#if defined(ONPIXEL_LIB)
namespace pixel
{
    extern "C" ONPIXEL_EXPORT void init();
}
#endif
