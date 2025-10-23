#include "X3DLayerLocator.h"
#include "../../../CORE/AXCore/Ransac/PlaneParamEstimator.h"
#include "../../../CORE/AXCore/Ransac/LineParameterEstimator.h"

#include "utils/blobs.hpp"

#define CVPLOT_HEADER_ONLY
#include "CvPlot/cvplot.h"

struct UserData
{
    std::vector<cv::Mat> slices;
    int start, end;
};

static UserData userdata;

namespace llc
{
    class BlobT : public ShapeT
    {
    public:
        using ShapeT::ShapeT; // 继承构造函数

        int layer;

        double computeConfidence() const override
        {
            return getArea();
        }
    };

    /**
     * @brief get the quantile of the elements in data
     * 获取向量元素的分位数
     * @tparam T
     * @param _x data pointer
     * @param n data length
     * @param p probabilities. 0~1.
     * @return double
     */
    template<typename T>
    double quantile(T* _x, int n, double p)
    {
        double y;
        std::vector<T> x(_x, _x + n);
        std::sort(x.begin(), x.end(), [](T x1, T x2) { return x1 < x2; });
        double r = p * n;
        int k = static_cast<int>(floor(r + 0.5));
        int kp1 = k + 1;
        r = r - k;
        if (k < 1)
            k = 1;
        kp1 = (kp1 < n) ? kp1 : n;
        if (r == -0.5)
        {
            y = x[k - 1];
        }
        else
        {
            y = (0.5 + r) * x[kp1 - 1] + (0.5 - r) * x[k - 1];
        }
        return y;
    }

    template<typename T>
    double qmean(T* _x, int n)
    {
        if (n <= 3)
            return std::numeric_limits<double>::quiet_NaN();

        double Q3 = quantile<T>(_x, n, 0.75);
        double Q1 = quantile<T>(_x, n, 0.25);
        double IQR = Q3 - Q1;

        // 定义离群点的范围
        double lowerBound = Q1 - 1.5 * IQR;
        double upperBound = Q3 + 1.5 * IQR;

        // 移除离群点
        std::vector<T> filtered;
        filtered.reserve(n);
        std::vector<T> x(_x, _x + n);
        for (double val : x)
        {
            if (val >= lowerBound && val <= upperBound)
                filtered.push_back(val);
        }

        // 计算均值
        double sum = std::accumulate(filtered.begin(), filtered.end(), 0.0);
        return filtered.empty() ? 0.0 : sum / filtered.size();
    }

    inline double quality(const cv::Mat& gray)
    {
        cv::Mat mean, stddev;
        cv::meanStdDev(gray, mean, stddev);
        return stddev.at<double>(0, 0);
    }

    class VLine : public CvPlot::VerticalLine
    {
        double x_;
        bool dragging_;
        double offset_;

    public:
        VLine(double pos = std::nan(""), const std::string& lineSpec = "-") :
            VerticalLine(pos, lineSpec), x_(pos), dragging_(false), offset_(NAN) {}

        ~VLine() { CvPlot::VerticalLine::~VerticalLine(); }

        VerticalLine& setPos(double pos)
        {
            x_ = pos;
            return VerticalLine::setPos(pos);
        }

        bool hitTest(const CvPlot::MouseEvent& ent)
        {
            if (abs(x_ - ent.pos().x) < 2.0)
                return true;
            else
                return false;
        }

        std::pair<bool, int> mouseEvent(const CvPlot::MouseEvent& ent)
        {
            if (ent.event() == cv::MouseEventTypes::EVENT_LBUTTONDOWN && hitTest(ent))
            {
                dragging_ = true;
                offset_ = ent.pos().x - x_;
                return std::pair(true, cvRound(x_));
            }
            if (dragging_ && ent.event() == cv::MouseEventTypes::EVENT_MOUSEMOVE)
            {
                setPos(ent.pos().x - offset_);
                return std::pair(true, cvRound(x_));
            }
            if (dragging_ && ent.event() == cv::MouseEventTypes::EVENT_LBUTTONUP)
            {
                dragging_ = false;
                return std::pair(true, cvRound(x_));
            }

            return std::pair(false, cvRound(x_));
        }
    };
}

X3DLLMaxQuality::X3DLLMaxQuality(const QByteArray& name, XObject* parent) :
    X3DLayerLocator(name, parent)
{
    AXT_RESET_PROPERTIES;
}

X3DLLMaxQuality::~X3DLLMaxQuality()
{
}

bool X3DLLMaxQuality::execute(const XMat3D& model, const QVariantMap& userData)
{
    // reset out parameter
    m_outNormal = D3(0, 0, 1);
    m_outReturnIndex.clear();

    using namespace llc;
    double bestQuai = 0.;
    int start = MAX(0, m_propSearchStart);
    int end = MIN(model._layers(), m_propSearchEnd);

    if (m_propMode == Debug)
        cv::namedWindow("debug", cv::WINDOW_NORMAL);

    std::vector<double> data(model._layers(), 0);
    std::vector<cv::Mat> img4debug(end - start);
    int idx = 0;

    for (int l = start; l < end; l++)
    {
        cv::Mat slice;
        model.getSliceZ(slice, l);
        double q = quality(slice);
        data[l] = q;

        cv::putText(slice, std::to_string(q), cv::Point(20, 20), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar::all(255));
        img4debug[l - start] = slice;

        if (q > bestQuai)
        {
            bestQuai = q;
            idx = l;
        }
    }

    m_outReturnIndex.append(idx);

    if (m_propMode == Debug)
    {
        userdata.slices = img4debug;
        userdata.start = start;
        userdata.end = end;

        // 创建滑块
        cv::createTrackbar(
            "layer", "debug", nullptr, model._layers() - 1, [](int pos, void* userdata) {
                auto* set = static_cast<UserData*>(userdata);
                if (set && pos >= set->start && pos < set->end)
                    cv::imshow("debug", set->slices[pos - set->start]);
            },
            &userdata);

        cv::setTrackbarPos("layer", "debug", start);
        cv::imshow("debug", img4debug[0]);
        cv::waitKey();
        cv::destroyWindow("debug");
    }

    return true;
}

struct DataSet
{
    std::vector<cv::Mat> slices;
    int start;
    int end;
};

X3DLLShapeExtract::X3DLLShapeExtract(const QByteArray& name, XObject* parent) :
    X3DLayerLocator(name, parent)
{
    AXT_RESET_PROPERTIES;
}

X3DLLShapeExtract::~X3DLLShapeExtract()
{
}


bool X3DLLShapeExtract::execute(const XMat3D& model, const QVariantMap& userData)
{
    // reset out parameter
    m_outNormal = D3(0, 0, 1);
    m_outReturnIndex.clear();

    using namespace llc;
    int blockSize = 53;
    double C = -17.0;
    double factor = 1. / (1 << m_propPryDown);

    if (m_propMode == Debug)
        cv::namedWindow("debug", cv::WINDOW_NORMAL);

    ShapeFilter<BlobT> filter;

    filter << [&](const ShapeT& blob) {
        return (blob.getArea() > m_propMinBlobArea * factor * factor);
    };

    filter << [&](const ShapeT& blob) {
        // 按轮廓到边框的距离筛选
        auto roi = blob.boundingRect();
        float cx = roi.x + roi.width / 2;
        float cy = roi.y + roi.height / 2;
        float width = MIN(roi.width, roi.height);
        float height = MAX(roi.width, roi.height);
        float axisRadio = height / width;

        return (axisRadio > m_propMinAxisRadio) &&
               (axisRadio < m_propMaxAxisRadio) &&
               (width > m_propMinShortAxis * factor) &&
               (width < m_propMaxShortAxis * factor);
    };

    std::vector<BlobT> centers;
    std::vector<cv::Mat> img4debug;

    int start = MAX(0, m_propSearchStart);
    int end = MIN(model._layers(), m_propSearchEnd);

    for (int l = start; l < end; l++)
    {
        cv::Mat slice;
        model.getSliceZ(slice, l);

        cv::Mat scaled = slice.clone();

        for (int i = 0; i < m_propPryDown; ++i)
            cv::pyrDown(scaled, scaled); // 每次缩小为原来的一半

        cv::Mat canvas;
        if (m_propMode == Debug)
            cv::cvtColor(scaled, canvas, cv::COLOR_GRAY2BGR);

        cv::Mat binary;
        if (m_propAutoBinarize)
            cv::adaptiveThreshold(scaled, binary, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, blockSize, C);
        else
            cv::threshold(scaled, binary, m_propIsoValue, 255, cv::THRESH_BINARY);

        std::vector<BlobT> blobs;
        findBlobs(binary, blobs, filter);

        if (m_propMode == Debug)
        {
            for (int i = 0; i < blobs.size(); i++)
                cv::polylines(canvas, blobs[i].get(), true, cv::Scalar(0, 255, 0));
            img4debug.push_back(canvas);
        }

        for (size_t i = 0; i < blobs.size(); i++)
        {
            blobs[i].layer = l;
            bool is_new = true;
            for (size_t j = 0; j < centers.size(); j++)
            {
                double dist = cv::norm(centers[j].getCentroid() - blobs[i].getCentroid());
                is_new = dist >= centers[j].getRadius() && dist >= blobs[i].getRadius();

                if (!is_new)
                {
                    if (blobs[i].getConfidence() > centers[j].getConfidence())
                        centers[j] = blobs[i];
                    break;
                }
            }

            if (is_new)
                centers.push_back(blobs[i]);
        }
    }

    if (m_propMode == Debug && !img4debug.empty())
    {
        userdata.slices = img4debug;
        userdata.start = start;
        userdata.end = end;

        // 创建滑块
        cv::createTrackbar(
            "layer", "debug", nullptr, model._layers() - 1, [](int pos, void* userdata) {
                auto* set = static_cast<UserData*>(userdata);
                if (set && pos >= set->start && pos < set->end)
                    cv::imshow("debug", set->slices[pos - set->start]);
            },
            &userdata);

        cv::setTrackbarPos("layer", "debug", start);
        cv::imshow("debug", img4debug[0]);
        cv::waitKey();
        cv::destroyWindow("debug");
    }

    if (m_propFitInPlane)
    {
        Ransac<cv::Vec3d, double> ransac;
        std::vector<cv::Vec3d> points;

        factor = 1. / factor;
        for (auto& center : centers)
            points.emplace_back(center.getCentroid().x * factor, center.getCentroid().y * factor, center.layer);

        std::vector<double> parameters;
        PlaneParaEstimator plane_estimator(1.5);

        if (points.size() < 100)
            Ransac<cv::Vec<double, 3>, double>::compute(parameters, &plane_estimator, points, 3);
        else
            Ransac<cv::Vec<double, 3>, double>::compute(parameters, &plane_estimator, points, 10, 0.8, 0.2);

        if (parameters.size() < 4)
        {
            runTimeErrorMessage("平面拟合失败", false, true);
            return false;
        }

        m_outNormal = D3(parameters[0], parameters[1], parameters[2]);
        m_outReturnIndex.append(-parameters[3]);

        if (m_propMode == Debug)
        {
            printf("Plane: %lfx + %lfy + %lfz + %lf = 0\n", parameters[0], parameters[1], parameters[2], parameters[3]);

            double Mean, Stdev, Lower, Upper;
            int Count = 0;
            Lower = Upper = 0.0;
            Mean = Stdev = 0.0;
            for (auto pt : points)
            {
                cv::Vec3d nor(parameters[0], parameters[1], parameters[2]);
                double dist = pt.dot(nor) + parameters[3];
                if (abs(dist) < 2.0)
                {
                    Lower = MIN(dist, Lower);
                    Upper = MAX(dist, Upper);
                    Mean += abs(dist);
                    Stdev += dist * dist;
                    Count++;
                }
            }

            Mean /= Count;
            Stdev = sqrt(Stdev / Count);

            std::cout << "Fit mean: " << Mean << "\n"
                      << "Fit stdev: " << Stdev << "\n"
                      << "Polar diff: " << Upper - Lower << "\n";
        }
    }
    else
    {
        std::vector<double> data(centers.size());
        for (int i = 0; i < centers.size(); i++)
            data[i] = centers[i].layer;

        double mean = qmean(data.data(), data.size());
        m_outReturnIndex.append(mean);
    }

    return true;
}