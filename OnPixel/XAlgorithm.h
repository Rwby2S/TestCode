#pragma once

#include <opencv2/core.hpp>
#include "Common.h"
//#include "nlohmann/json_fwd.hpp"

Q_DECLARE_METATYPE(cv::Mat)

class ONPIXEL_EXPORT GlobalRegister
{
public:
	using Creator = std::function<QObject*(QObject*)>;

	static GlobalRegister& instance(); // 只声明

	void registerCreator(const QString& name, Creator creator)
	{
		map_[name] = creator;
	}

	QStringList keys() const
	{
		return map_.keys();
	}

	QObject* create(const QString& name, QObject* parent = nullptr)
	{
		if (!map_.contains(name))
			nullptr;
		QObject* another = map_[name](parent);
		another->setObjectName(name);
		return another;
	}

private:
	QMap<QString, Creator> map_;
};

template<typename T, template<typename> class PtrType>
class PtrBase
{
public:
	using Type = T;
	using Pointer = PtrType<T>;

	PtrBase() { typeCheck(); }

	PtrBase(const PtrBase&) = default;
	PtrBase& operator=(const PtrBase&) = default;

	explicit PtrBase(const Pointer& ptr) :
		ptr_(ptr)
	{
		typeCheck();
		if (auto strong = lock())
		{
			strong->setObjectName(strong->objectName());
		}
	}

	bool operator==(const PtrBase& other) const { return ptr_ == other.ptr_; }
	bool operator!=(const PtrBase& other) const { return ptr_ != other.ptr_; }

	T* get() { return lock().data(); }
	const T* get() const { return lock().data(); }

	T* operator->() { return lock().data(); }
	const T* operator->() const { return lock().data(); }

	// lock() 函数
	QSharedPointer<T> lock() const
	{
		return lockImpl(ptr_);
	}

	explicit operator bool() const noexcept
	{
		return isValid(ptr_);
	}

	QString typeName() const
	{
		auto strong = lock();
		return strong ? strong->objectName() : "None";
	}

	void parse(const QJsonObject& j) {
		if (auto object = lock())
		{
			const QMetaObject* meta = object->metaObject();

			for (auto it = j.begin(); it != j.end(); ++it)
			{
				const QString key = it.key();
				const QJsonValue value = it.value();

				int propIndex = meta->indexOfProperty(key.toUtf8().constData());
				if (propIndex < 0)
					continue;

				QMetaProperty prop = meta->property(propIndex);
				int typeId = prop.userType();

				QVariant var;

				if (prop.isEnumType() && value.isString())
				{
					int enumValue = prop.enumerator().keyToValue(value.toString().toUtf8().constData());
					var = enumValue;
				}
				else if (typeId == QMetaType::Int && value.isDouble())
					var = value.toInt();
				else if (typeId == QMetaType::Double && value.isDouble())
					var = value.toDouble();
				else if (typeId == QMetaType::Bool && value.isBool())
					var = value.toBool();
				else if (typeId == QMetaType::QString && value.isString())
					var = value.toString();
				else if ((typeId == QMetaType::QPoint || typeId == QMetaType::QPointF) &&
					value.isArray() && value.toArray().size() == 2)
				{
					QJsonArray arr = value.toArray();
					if (typeId == QMetaType::QPoint)
						var = QPoint(arr[0].toInt(), arr[1].toInt());
					else
						var = QPointF(arr[0].toDouble(), arr[1].toDouble());
				}
				else
				{
					// 对于复杂或未知类型，直接序列化为字符串（JSON 文本）
					QJsonDocument doc(value.toObject());
					var = QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
				}

				object->setProperty(key.toUtf8().constData(), var);

			}
		}
	}

	QJsonObject dump() const {
		QJsonObject json;
		json["name"] = typeName();

		auto object = lock();
		if (!object)
			return json;

		json["generated"] = true;

		const QMetaObject* meta = object->metaObject();
		for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i)
		{
			QMetaProperty prop = meta->property(i);
			if (!prop.isReadable() || !prop.isWritable())
				continue;

			QVariant value = prop.read(object.data());
			QString propName = QString::fromLatin1(prop.name());

			if (prop.isEnumType())
			{
				json[propName] = QString::fromLatin1(prop.enumerator().valueToKey(value.toInt()));
			}
			else if (value.type() == QMetaType::Int)
				json[propName] = value.toInt();
			else if (value.type() == QMetaType::Double)
				json[propName] = value.toDouble();
			else if (value.type() == QMetaType::Bool)
				json[propName] = value.toBool();
			else if (value.type() == QMetaType::QPointF)
			{
				QPointF pt = value.toPointF();
				json[propName] = QJsonArray{ pt.x(), pt.y() };
			}
			else if (value.type() == QMetaType::QPoint)
			{
				QPoint pt = value.toPoint();
				json[propName] = QJsonArray{ pt.x(), pt.y() };
			}
			else if (value.canConvert<QString>())
				json[propName] = value.toString();
			else
			{
				// fallback: QVariant 转 JSON 字符串
				json[propName] = value.toString();
			}
		}

		return json;
	}

protected:
	void typeCheck() const
	{
		static_assert(std::is_base_of_v<QObject, T>, "T must inherit QObject");
	}

	// QSharedPointer 版本
	template<typename P = Pointer>
	static auto isValid(const P& p) -> typename std::enable_if<std::is_same<P, QSharedPointer<T>>::value, bool>::type
	{
		return p != nullptr;
	}

	// 其他 Qt 指针（例如 QPointer）
	template<typename P = Pointer>
	static auto isValid(const P& p) -> typename std::enable_if<!std::is_same<P, QSharedPointer<T>>::value, bool>::type
	{
		return !p.isNull();
	}

	// QSharedPointer<T> 特化版本
	template<typename P = Pointer>
	static auto lockImpl(const P& p) -> typename std::enable_if<std::is_same<P, QSharedPointer<T>>::value, QSharedPointer<T>>::type
	{
		return p;
	}

	// 其他指针（例如 QPointer<T>）版本
	template<typename P = Pointer>
	static auto lockImpl(const P& p) -> typename std::enable_if<!std::is_same<P, QSharedPointer<T>>::value, QSharedPointer<T>>::type
	{
		return p.toStrongRef();
	}

	Pointer ptr_;
};

template<typename T>
class MetaPtr;

template<typename T>
class Watcher : public PtrBase<T, QWeakPointer>
{
public:
	using Base = PtrBase<T, QWeakPointer>;
	using Pointer = typename Base::Pointer;

	Watcher() :
		Base() {}

	explicit Watcher(const QSharedPointer<T>& strong) :
		Base(strong) {}

	// 方便从 MetaPtr<T> 构造弱指针
	explicit Watcher(const MetaPtr<T>& strong) :
		Base(strong.lock()) // lock() 返回 QSharedPointer<T>
	{
	}

	// 其余代码保持不变...
};

template<typename T>
class MetaPtr : public PtrBase<T, QSharedPointer>
{
public:
	using Base = PtrBase<T, QSharedPointer>;
	using Pointer = typename Base::Pointer;
	using Creator = std::function<QObject*(QObject*)>;

	MetaPtr() :
		Base() {}

	MetaPtr(T* ptr) :
		Base(Pointer(ptr)) {}

	MetaPtr(const MetaPtr& other) :
		Base(other) {}

	MetaPtr& operator=(const MetaPtr& other)
	{
		if (this != &other)
		{
			Base::operator=(other); // 调用基类的赋值
		}
		return *this;
	}

	explicit MetaPtr(const Watcher<T>& weakPtr) :
		Base(weakPtr.lock()) {}

	T* operator->() { return this->ptr_.data(); }
	const T* operator->() const { return this->ptr_.data(); }

	MetaPtr<T> clone(QObject* parent) const
	{
		MetaPtr<T> other;
		if (this->ptr_)
		{
			other = MetaPtr<T>::Create(this->typeName(), parent);
			const QMetaObject* meta = this->ptr_->metaObject();
			for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i)
			{
				QMetaProperty prop = meta->property(i);
				if (prop.isReadable() && prop.isWritable())
				{
					QVariant value = prop.read(this->ptr_.get());
					prop.write(other.get(), value);
				}
			}
		}
		return other;
	}

	static GlobalRegister& factoryMap() { return GlobalRegister::instance(); }

	static void registerCreator(const QString& name, Creator creator) { factoryMap().registerCreator(name, creator); }

	static QStringList keys() { return factoryMap().keys(); }

	static int indexOfType(const MetaPtr<T>& other)
	{
		if (!other.ptr_)
			return 0;
		QStringList keys = MetaPtr<T>::keys();
		return keys.indexOf(other.typeName()) + 1;
	}

	template<typename... Args>
	static MetaPtr<T> New(Args&&... args)
	{
		// 使用 QSharedPointer::create 在堆上构造
		return MetaPtr<T>(QSharedPointer<T>::create(std::forward<Args>(args)...));
	}

	static MetaPtr<T> Create(const QString& name, QObject* parent)
	{
		T* obj = qobject_cast<T*>(factoryMap().create(name, parent));
		return MetaPtr<T>(obj); // 返回一个新的 MetaPtr
	}

private:
	// 额外的构造函数，用于 New 内部
	explicit MetaPtr(const Pointer& p) :
		Base(p) {}
};

// 通用算法接口
class ONPIXEL_EXPORT XAlgorithm : public QObject
{
	Q_OBJECT
public:
	using QObject::QObject;

	virtual void setParams(const QVariantMap& params)
	{
		const QMetaObject* metaObj = this->metaObject();

		for (auto it = params.begin(); it != params.end(); ++it)
		{
			int index = metaObj->indexOfProperty(it.key().toUtf8().constData());
			if (index >= 0)
			{
				QMetaProperty prop = metaObj->property(index);
				if (prop.isWritable())
				{
					if (!prop.write(this, it.value()))
					{
						qWarning() << "Failed to write property:" << it.key() << "value type:" << it.value().typeName();
					}
				}
			}
			else if (!it.value().canConvert<cv::Mat>())
			{
				qWarning() << "Unknown property:" << it.key();
			}
		}
	}

	virtual void run() = 0;
	virtual QVariantMap getReturn() const = 0;
};

Q_DECLARE_METATYPE(MetaPtr<XAlgorithm>)
Q_DECLARE_METATYPE(Watcher<XAlgorithm>)

