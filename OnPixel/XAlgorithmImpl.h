#pragma once

#include <QVariant>
#include <opencv2/imgproc.hpp>

#include "XAlgorithm.h"

template<typename T>
const T* __get_parameter(const QVariantMap& map, const QString& key)
{
	static T temp;
	if (map.contains(key) && map.value(key).canConvert<T>())
	{
		temp = map.value(key).value<T>();
		return &temp;
	}
	return nullptr;
}

class __cv_threshold : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    enum Type
    {
        Binary = cv::THRESH_BINARY,
        BinaryInv = cv::THRESH_BINARY_INV,
    };
    Q_ENUM(Type)

    DEF_SIGNED_PROPERTY_WITH_META(double, Threshold, "alias=阈值;min=0;max=255;singleStep=1")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(Type, Method, "二值化方法")

public:
    __cv_threshold(QObject* parent = nullptr) :
        XAlgorithm(parent)
    {
        m_Threshold = 128.0;
        m_Method = Binary;
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image' parameter.";

        if (auto mask = __get_parameter<cv::Mat>(params, "mask"))
            mask_ = *mask;
        else
            qWarning() << "Missing or invalid 'mask' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray;
        if (input_.channels() == 3)
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        else if (input_.channels() == 4)
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
        else
            gray = input_;

        cv::threshold(gray, result_, m_Threshold, 255, m_Method);

        if (!mask_.empty())
            result_ &= mask_;
    }

    QVariantMap getReturn() const override
    {
        return { { "image", QVariant::fromValue(result_) } };
    }

private:
    cv::Mat input_;
    cv::Mat result_;
    cv::Mat mask_;
};

class __cv_blur : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    enum Type
    {
        Const = cv::BORDER_CONSTANT,
        Replicate = cv::BORDER_REPLICATE,
        Reflect = cv::BORDER_REFLECT
    };
    Q_ENUM(Type)

    // 模糊类型
    enum BlurType
    {
        Box, // 均值滤波
        Gaussian, // 高斯滤波
        Median, // 中值滤波
        Max, // 最大值滤波
        Min // 最小值滤波
    };
    Q_ENUM(BlurType)

    DEF_SIGNED_PROPERTY_WITH_META(int, KSize, "alias=核尺寸;min=3;max=999;singleStep=2")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(Type, BorderType, "边界填充")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(BlurType, Type, "模糊类型")

public:
    __cv_blur(QObject* parent = nullptr) :
        XAlgorithm(parent)
    {
        m_KSize = 3;
        m_BorderType = Const;
        m_Type = Box;
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image'";

        if (auto mask = __get_parameter<cv::Mat>(params, "mask"))
            mask_ = *mask;
        else
            qWarning() << "Missing or invalid 'mask' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray;
        if (input_.channels() == 3)
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        else if (input_.channels() == 4)
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
        else
            gray = input_;

        switch (m_Type)
        {
        case Box:
            cv::blur(gray, result_, cv::Size(m_KSize, m_KSize), cv::Point(-1, -1), m_BorderType);
            break;

        case Gaussian:
            // sigmaX = 0 表示自动根据核大小计算
            cv::GaussianBlur(gray, result_, cv::Size(m_KSize, m_KSize), 0, 0, m_BorderType);
            break;

        case Median:
            // 中值滤波核必须是奇数
            cv::medianBlur(gray, result_, m_KSize);
            break;

        case Max:
        {
            // 最大值滤波等价于膨胀
            cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(m_KSize, m_KSize));
            cv::dilate(gray, result_, kernel);
        }
        break;

        case Min:
        {
            // 最小值滤波等价于腐蚀
            cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(m_KSize, m_KSize));
            cv::erode(gray, result_, kernel);
        }
        break;

        default:
            qWarning() << "Unknown blur type, fallback to Box blur";
            cv::blur(gray, result_, cv::Size(m_KSize, m_KSize), cv::Point(-1, -1), m_BorderType);
            break;
        }
    }

    QVariantMap getReturn() const override
    {
        return { { "image", QVariant::fromValue(result_) } };
    }

private:
    cv::Mat input_;
    cv::Mat result_;
    cv::Mat mask_;
};

class __cv_adaptive_threshold : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    enum Method
    {
        Gaussian = cv::ADAPTIVE_THRESH_GAUSSIAN_C,
        Mean = cv::ADAPTIVE_THRESH_MEAN_C,
    };
    Q_ENUM(Method)

    enum Type
    {
        Binary = cv::THRESH_BINARY,
        BinaryInv = cv::THRESH_BINARY_INV,
    };
    Q_ENUM(Type)

    DEF_SIGNED_PROPERTY(Method, AdaptiveMethod)
    DEF_SIGNED_PROPERTY(Type, ThresholdType)
    DEF_SIGNED_PROPERTY_WITH_META(int, BlockSize, "min=3;max=999;singleStep=2")
    DEF_SIGNED_PROPERTY(double, C)

public:
    __cv_adaptive_threshold(QObject* parent = nullptr) :
        XAlgorithm(parent)
    {
        m_AdaptiveMethod = Mean;
        m_ThresholdType = Binary;
        m_BlockSize = 33;
        m_C = 0;
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image'";

        if (auto mask = __get_parameter<cv::Mat>(params, "mask"))
            mask_ = *mask;
        else
            qWarning() << "Missing or invalid 'mask' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray;
        if (input_.channels() == 3)
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        else if (input_.channels() == 4)
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
        else
            gray = input_;

        cv::adaptiveThreshold(gray, result_, 255, m_AdaptiveMethod, m_ThresholdType, m_BlockSize, m_C);

        if (!mask_.empty())
            result_ &= mask_;
    }

    QVariantMap getReturn() const override
    {
        return { { "image", QVariant::fromValue(result_) } };
    }

private:
    cv::Mat input_;
    cv::Mat result_;
    cv::Mat mask_;
};

#include "utils/blobs.h"

class BlobExtractor : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    enum Method
    {
        Gaussian = cv::ADAPTIVE_THRESH_GAUSSIAN_C,
        Mean = cv::ADAPTIVE_THRESH_MEAN_C,
        None = 3
    };
    Q_ENUM(Method)

    enum Type
    {
        Binary = cv::THRESH_BINARY,
        BinaryInv = cv::THRESH_BINARY_INV,
    };
    Q_ENUM(Type)

    DEF_SIGNED_PROPERTY_WITH_ALIAS(Method, AdaptiveMethod, "自适应方法")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(Type, ThresholdType, "阈值类型")
    DEF_SIGNED_PROPERTY_WITH_META(int, BlockSize, "alias=分块大小;min=3;max=999;singleStep=2")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, Threshold, "外轮廓阈值")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, IsoValue, "内轮廓阈值")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MinArea, "面积下界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MinShortAxis, "短边下界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MaxShortAxis, "短边上界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MinAxisRadio, "长宽比下界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MaxAxisRadio, "长宽比上界")

public:
    BlobExtractor(QObject* parent = nullptr) :
        XAlgorithm(parent)
    {
        m_AdaptiveMethod = Mean;
        m_ThresholdType = BinaryInv;
        m_BlockSize = 53;
        m_Threshold = -7;
        m_IsoValue = 128;
        m_MinArea = 100;
        m_MinShortAxis = 10;
        m_MaxShortAxis = 1000;
        m_MinAxisRadio = 0.;
        m_MaxAxisRadio = 10.0;
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image'";

        if (auto mask = __get_parameter<cv::Mat>(params, "mask"))
            mask_ = *mask;
        else
            qWarning() << "Missing or invalid 'mask' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray, image;
        if (input_.channels() == 3)
        {
            image = input_.clone();
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        }
        else if (input_.channels() == 4)
        {
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
            cv::cvtColor(gray, image, cv::COLOR_GRAY2BGR);
        }
        else
        {
            gray = input_.clone();
            cv::cvtColor(input_, image, cv::COLOR_GRAY2BGR);
        }
        result_ = image;

        cv::Mat binary;
        if (m_AdaptiveMethod == None)
            cv::threshold(gray, binary, m_Threshold, 255, m_ThresholdType);
        else
            cv::adaptiveThreshold(gray, binary, 255, m_AdaptiveMethod, m_ThresholdType, m_BlockSize, m_Threshold);

        if (!mask_.empty())
            binary &= mask_;

        ShapeFilter<ShapeT> filter;

        filter << [&](const ShapeT& blob) {
            return (blob.getArea() > m_MinArea);
        };

        filter << [&](const ShapeT& blob) {
            // 按轮廓到边框的距离筛选
            auto roi = blob.boundingRect();
            float cx = roi.x + roi.width / 2;
            float cy = roi.y + roi.height / 2;
            float width = MIN(roi.width, roi.height);
            float height = MAX(roi.width, roi.height);
            float axisRadio = height / width;

            return (axisRadio > m_MinAxisRadio) &&
                   (axisRadio < m_MaxAxisRadio) &&
                   (width > m_MinShortAxis) &&
                   (width < m_MaxShortAxis);
        };

        std::vector<ShapeT> blobs;
        findBlobs(binary, blobs, filter);

        cv::Mat filtered = cv::Mat::zeros(binary.size(), CV_8U);
        solder_area_ = 0;
        bubble_area_ = 0;
        bubble_radio_ = 0;

        for (const auto& blob : blobs)
        {
            cv::polylines(result_, blob.get(), true, cv::Scalar(0, 255, 0));
            cv::fillPoly(filtered, blob.get(), cv::Scalar::all(255));
            solder_area_ += blob.getArea();
        }

        solder_mask_ = filtered.clone();
        cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5));
        cv::erode(filtered, filtered, kernel);

        cv::Mat bubble;
        cv::threshold(gray, bubble, m_IsoValue, 255, m_ThresholdType == cv::THRESH_BINARY ? cv::THRESH_BINARY_INV : cv::THRESH_BINARY);
        bubble &= filtered;
        bubble_mask_ = bubble;
        solder_mask_ -= bubble;

        std::vector<ShapeT> shapes;
        findBlobs(bubble, shapes);

        for (const auto& blob : shapes)
        {
            cv::polylines(result_, blob.get(), true, cv::Scalar(0, 255, 255));
            bubble_area_ += blob.getArea();
        }

        bubble_radio_ = bubble_area_ / solder_area_;
        solder_area_ -= bubble_area_;
    }

    QVariantMap getReturn() const override
    {
        return { { "image", QVariant::fromValue(result_) },
                 { "solder-mask", QVariant::fromValue(solder_mask_) },
                 { "bubble-mask", QVariant::fromValue(bubble_mask_) },
                 { "bubble-radio", QVariant::fromValue(bubble_radio_) },
                 { "bubble", QVariant::fromValue(bubble_area_) },
                 { "area", QVariant::fromValue(solder_area_) } };
    }

private:
    cv::Mat input_;
    cv::Mat mask_;
    cv::Mat result_;
    cv::Mat solder_mask_;
    cv::Mat bubble_mask_;
    double bubble_radio_;
    double solder_area_;
    double bubble_area_;
};

class ShapeSegmenter : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    enum Method
    {
        Mean = cv::ADAPTIVE_THRESH_MEAN_C,
        Gaussian = cv::ADAPTIVE_THRESH_GAUSSIAN_C,
        None = 2
    };
    Q_ENUM(Method)

    enum Type
    {
        Binary = cv::THRESH_BINARY,
        BinaryInv = cv::THRESH_BINARY_INV,
    };
    Q_ENUM(Type)

    DEF_SIGNED_PROPERTY_WITH_ALIAS(Method, AdaptiveMethod, "自适应方法")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(Type, ThresholdType, "阈值类型")
    DEF_SIGNED_PROPERTY_WITH_META(int, BlockSize, "alias=分块大小;min=3;max=999;singleStep=2")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, Threshold, "外轮廓阈值")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MinArea, "面积下界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MinShortAxis, "短边下界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MaxShortAxis, "短边上界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MinAxisRadio, "长宽比下界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(double, MaxAxisRadio, "长宽比上界")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(bool, External, "仅搜索外轮廓")

public:
    ShapeSegmenter(QObject* parent = nullptr) :
        XAlgorithm(parent)
    {
        m_AdaptiveMethod = Mean;
        m_ThresholdType = Binary;
        m_BlockSize = 53;
        m_Threshold = -7;
        m_MinArea = 100;
        m_MinShortAxis = 10;
        m_MaxShortAxis = 50;
        m_MinAxisRadio = 1.0;
        m_MaxAxisRadio = 10.0;
        m_External = true;
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image'";

        if (auto mask = __get_parameter<cv::Mat>(params, "mask"))
            mask_ = *mask;
        else
            qWarning() << "Missing or invalid 'mask' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray, image;
        if (input_.channels() == 3)
        {
            image = input_.clone();
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        }
        else if (input_.channels() == 4)
        {
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
            cv::cvtColor(gray, image, cv::COLOR_GRAY2BGR);
        }
        else
        {
            gray = input_.clone();
            cv::cvtColor(input_, image, cv::COLOR_GRAY2BGR);
        }

        result_ = image;

        if (m_AdaptiveMethod == None)
            cv::threshold(gray, binary_, m_Threshold, 255, m_ThresholdType);
        else
            cv::adaptiveThreshold(gray, binary_, 255, m_AdaptiveMethod, m_ThresholdType, m_BlockSize, m_Threshold);

        if (!mask_.empty())
            binary_ &= mask_;

        ShapeFilter<ShapeT> filter;

        filter << [&](const ShapeT& blob) {
            return (blob.getArea() > m_MinArea);
        };

        filter << [&](const ShapeT& blob) {
            // 按轮廓到边框的距离筛选
            auto roi = blob.boundingRect();
            float cx = roi.x + roi.width / 2;
            float cy = roi.y + roi.height / 2;
            float width = MIN(roi.width, roi.height);
            float height = MAX(roi.width, roi.height);
            float axisRadio = height / width;

            return (axisRadio > m_MinAxisRadio) &&
                   (axisRadio < m_MaxAxisRadio) &&
                   (width > m_MinShortAxis) &&
                   (width < m_MaxShortAxis);
        };

        std::vector<ShapeT> blobs;
        findBlobs(binary_, blobs, filter, m_External ? cv::RETR_EXTERNAL : cv::RETR_LIST);

        cv::Mat filtered = cv::Mat::zeros(binary_.size(), CV_8U);
        shapes_.clear();

        for (const auto& blob : blobs)
        {
            cv::polylines(result_, blob.get(), true, cv::Scalar(0, 255, 0));
            cv::fillPoly(filtered, blob.get(), cv::Scalar::all(255));
            shapes_.append(QVariant::fromValue(blob)); // 用于回传数据
        }
    }

    QVariantMap getReturn() const override
    {
        return { { "image", QVariant::fromValue(result_) },
                 { "origin", QVariant::fromValue(input_) },
                 { "binary", QVariant::fromValue(binary_) },
                 { "shapes", shapes_ } };
    }

private:
    cv::Mat input_;
    cv::Mat result_;
    cv::Mat binary_;
    cv::Mat mask_;
    QVariantList shapes_;
};

#include "utils/imgfilter.h"

class AutoLutMapper : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    DEF_SIGNED_PROPERTY_WITH_ALIAS(QPoint, Offset, "两侧偏移")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(QPointF, LeftBound, "左端点")
    DEF_SIGNED_PROPERTY_WITH_ALIAS(QPointF, RightBound, "右端点")

public:
    AutoLutMapper(QObject* parent = nullptr) :
        XAlgorithm(parent)
    {
        m_Offset = QPoint(-20, 20);
        m_LeftBound = QPointF(0.1, 10);
        m_RightBound = QPointF(0.9, 246);
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image'";

        if (auto mask = __get_parameter<cv::Mat>(params, "mask"))
            mask_ = *mask;
        else
            qWarning() << "Missing or invalid 'mask' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray, image;
        if (input_.channels() == 3)
        {
            image = input_.clone();
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        }
        else if (input_.channels() == 4)
        {
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
            cv::cvtColor(gray, image, cv::COLOR_GRAY2BGR);
        }
        else
        {
            gray = input_.clone();
            cv::cvtColor(input_, image, cv::COLOR_GRAY2BGR);
        }

        lut_ = AutoLut(gray, cv::Point(m_Offset.x(), m_Offset.y()), cv::Point2f(m_LeftBound.x(), m_LeftBound.y()), cv::Point2f(m_RightBound.x(), m_RightBound.y()));
        cv::LUT(gray, lut_, result_);
    }

    QVariantMap getReturn() const override
    {
        return { { "lut", QVariant::fromValue(lut_) }, { "image", QVariant::fromValue(result_) } };
    }

private:
    cv::Mat input_;
    cv::Mat result_;
    cv::Mat mask_;
    cv::Mat lut_;
};

class DiffGuassian : public XAlgorithm
{
    Q_OBJECT

public:
    using XAlgorithm::XAlgorithm;

    DEF_SIGNED_PROPERTY_WITH_META(double, Sigma1, "alias=高斯Sigma1;min=0.1;max=50;singleStep=0.1")
    DEF_SIGNED_PROPERTY_WITH_META(double, Sigma2, "alias=高斯Sigma2;min=0.1;max=50;singleStep=0.1")

public:
    DiffGuassian(QObject* parent = nullptr)
        : XAlgorithm(parent)
    {
        m_Sigma1 = 1.0;
        m_Sigma2 = 2.0;
    }

    void setParams(const QVariantMap& params) override
    {
        if (auto image = __get_parameter<cv::Mat>(params, "image"))
            input_ = *image;
        else
            qWarning() << "Missing or invalid 'image' parameter.";

        XAlgorithm::setParams(params);
    }

    void run() override
    {
        cv::Mat gray;
        if (input_.channels() == 3)
            cv::cvtColor(input_, gray, cv::COLOR_BGR2GRAY);
        else if (input_.channels() == 4)
            cv::cvtColor(input_, gray, cv::COLOR_BGRA2GRAY);
        else
            gray = input_;

        cv::Mat blur1, blur2;

        // 计算两次高斯模糊
        cv::GaussianBlur(gray, blur1, cv::Size(0, 0), m_Sigma1);
        cv::GaussianBlur(gray, blur2, cv::Size(0, 0), m_Sigma2);

        // 高斯差分
        cv::subtract(blur1, blur2, result_);

        // 可选：归一化到 0~255
        cv::normalize(result_, result_, 0, 255, cv::NORM_MINMAX);
        result_.convertTo(result_, CV_8U);
    }

    QVariantMap getReturn() const override
    {
        return { { "image", QVariant::fromValue(result_) } };
    }

private:
    cv::Mat input_;
    cv::Mat result_;
};
