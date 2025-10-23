#pragma once

#include "../../CORE/AXVision/XAgrithm.h"

#include <vtkImageData.h>
#include <vtkSmartPointer.h>
#include <vtkTransform.h>
#include <vtkImageReslice.h>
#include <vtkImageImport.h>
#include <vtkDataArray.h>

namespace plane_slice_internal
{
    // 利用 Rodrigues 旋转公式，做平面法向矫正
    inline cv::Mat getRotationMatrix(const cv::Vec3d& n1, const cv::Vec3d& n2)
    {
        double dot = n1.dot(n2);
        if (std::abs(dot - 1.0) < 1e-6)
        {
            // 向量同向，无需旋转
            return cv::Mat::eye(3, 3, CV_64F);
        }
        else if (std::abs(dot + 1.0) < 1e-6)
        {
            // 向量反向，选择任意垂直方向构造180度旋转
            cv::Vec3d orthogonal = n1[0] != 0 || n1[1] != 0 ? cv::Vec3d(-n1[1], n1[0], 0) : cv::Vec3d(0, -n1[2], n1[1]);
            orthogonal = cv::normalize(orthogonal);
            cv::Mat vx = (cv::Mat_<double>(3, 3) << 0, -orthogonal[2], orthogonal[1], orthogonal[2], 0, -orthogonal[0], -orthogonal[1], orthogonal[0], 0);
            return cv::Mat::eye(3, 3, CV_64F) + 2 * vx * vx; // R = I + 2*V^2 for 180°
        }

        cv::Vec3d v = n1.cross(n2);
        double s = cv::norm(v);
        cv::Mat vx = (cv::Mat_<double>(3, 3) << 0, -v[2], v[1], v[2], 0, -v[0], -v[1], v[0], 0);
        return cv::Mat::eye(3, 3, CV_64F) + vx + vx * vx * ((1 - dot) / (s * s));
    }

    // 将坐标重新映射到范围内的辅助函数
    inline int wrapIndex(int idx, int maxVal)
    {
        if (idx < 0)
        {
            idx = maxVal + idx % maxVal;
        }
        return idx % maxVal;
    }

} // namespace plane_slice_internal

/**
 * @brief 切面提取
 * @param InputMat3d[in] 传入 ct 图像
 * @param parameters[in] 传入平面方程
 * @param offset[in]     传入 z 方向的偏置量，默认值为 0.0
 * @return cv::Mat[out]  返回切面图像
 */
inline cv::Mat PlaneSlice(const XMat3D& model, const std::vector<double>& parameters, double offset = 0.0)
{
    namespace inl = plane_slice_internal;
    cv::Mat R = inl::getRotationMatrix(cv::Vec3d(0, 0, 1), cv::Vec3d(parameters[0], parameters[1], parameters[2]));
    cv::Vec3d shift = cv::Vec3d(0, 0, -parameters[3] / parameters[2]); // - cv::Vec3d(0, 0, -cvRound(parameters_[3]));
    cv::Mat T = cv::Mat::eye(4, 4, CV_64F);
    R.copyTo(T(cv::Rect(0, 0, 3, 3)));
    T.at<double>(0, 3) = shift[0] + offset * parameters[0];
    T.at<double>(1, 3) = shift[1] + offset * parameters[1];
    T.at<double>(2, 3) = shift[2] + offset * parameters[2];

    int _cols = model._cols();
    int _rows = model._rows();
    int _layers = model._layers();

    // 使用 vtkImageImport 将 OpenCV 的数据映射到 VTK
    auto importer = vtkSmartPointer<vtkImageImport>::New();
    importer->SetDataSpacing(1.0, 1.0, 1.0);
    importer->SetDataOrigin(0.0, 0.0, 0.0);
    importer->SetWholeExtent(0, _cols - 1, 0, _rows - 1, 0, _layers - 1);
    importer->SetDataExtentToWholeExtent();
    importer->SetDataScalarTypeToUnsignedChar(); // 对应 CV_8U
    importer->SetNumberOfScalarComponents(1); // 单通道

    // 设置数据指针
    importer->SetImportVoidPointer(model.data);
    importer->Update();

    // 设置切割平面的平移和旋转矩阵
    vtkSmartPointer<vtkMatrix4x4> resliceAxes = vtkSmartPointer<vtkMatrix4x4>::New();
    // resliceAxes->SetData(reinterpret_cast<double*>(T.data));    // old version
    resliceAxes->DeepCopy(reinterpret_cast<double*>(T.data));

    vtkSmartPointer<vtkImageReslice> reslice = vtkSmartPointer<vtkImageReslice>::New();
    reslice->SetInputConnection(importer->GetOutputPort());
    reslice->SetResliceAxes(resliceAxes);
    reslice->SetOutputDimensionality(2);
    reslice->SetInterpolationModeToLinear();
    reslice->Update();

    vtkSmartPointer<vtkImageData> sliceImageData = reslice->GetOutput();

    // 将 vtkImageData 转换为 cv::Mat
    int* sliceDims = sliceImageData->GetDimensions();
    int width = sliceDims[0];
    int height = sliceDims[1];

    // 获取指向 vtkImageData 数据的指针
    auto* vtkDataPtr = static_cast<unsigned char*>(sliceImageData->GetScalarPointer());

    // 使用 cv::Mat 指向 vtkImageData 的数据
    cv::Mat slice(height, width, CV_8U);
    memcpy(slice.data, vtkDataPtr, slice.total());

    return slice;
}

inline cv::Mat PlaneSlice(const XMat3D& model, const D3& parameters, double offset = 0.0)
{
    return PlaneSlice(model, std::vector<double>{ parameters.x, parameters.y, parameters.z, 0 }, offset);
}
