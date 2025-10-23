#include "XAlgorithm.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QMetaProperty>
#include <QVariant>
#include <QDebug>

template<typename T, template<typename> class PtrType>
inline void PtrBase<T, PtrType>::parse(const QJsonObject& j) const
{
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


template<typename T, template<typename> class PtrType>
inline QJsonObject PtrBase<T, PtrType>::dump() const
{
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
		else if (value.typeId() == QMetaType::Int)
			json[propName] = value.toInt();
		else if (value.typeId() == QMetaType::Double)
			json[propName] = value.toDouble();
		else if (value.typeId() == QMetaType::Bool)
			json[propName] = value.toBool();
		else if (value.typeId() == QMetaType::QPointF)
		{
			QPointF pt = value.toPointF();
			json[propName] = QJsonArray{ pt.x(), pt.y() };
		}
		else if (value.typeId() == QMetaType::QPoint)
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