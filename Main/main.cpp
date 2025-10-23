#include "../OnPixel/PixelEditor.h"
#include "../OnPixel/ui_PixelEditor.h"
#include "../OnPixel/SceneView.h"
#include "../OnPixel/XAlgorithm.h"

#include <QApplication>
#include <QStyleFactory>

#include <iostream>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/highgui.hpp>

#include "Windows.h"

int main(int argc, char* argv[])
{
    // 设置控制台编码为 UTF-8
    SetConsoleOutputCP(CP_UTF8);

    // 创建应用程序对象
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    QTextCodec::setCodecForLocale(QTextCodec::codecForName("UTF-8"));

    // 设置应用程序使用的样式（可选：Fusion, Windows, etc.）
    app.setStyle(QStyleFactory::create("Fusion"));

    PixelEditor win;
    win.show();
    win.setScene(QImage("test.jpg"), "test");

    //cv::Mat gray = cv::imread("test.jpg", cv::IMREAD_GRAYSCALE);
    //cv::Mat binary;
    //cv::threshold(gray, binary, 128, 255, cv::THRESH_BINARY);
    //win.handler()->central_->addLayer("binary", binary);

    return app.exec();
}

#include <opencv2/opencv.hpp>
#include <vector>
#include <iostream>

int __main()
{
    while (true)
    {
        std::vector<cv::Mat> slices;

        // 构造模拟切片数据，假设是从 3D 图像中提取出来的
        for (int i = 0; i < 10; ++i)
        {
            cv::Mat slice = cv::Mat::zeros(200, 200, CV_8UC3);
            cv::putText(slice, "Slice " + std::to_string(i), { 50, 100 }, cv::FONT_HERSHEY_SIMPLEX, 1.0, { 255, 255, 255 }, 2);
            slices.push_back(slice);
        }

        // 创建窗口
        cv::namedWindow("debug", cv::WINDOW_NORMAL);

        // 创建滑动条
        //cv::createTrackbar("Slice", windowName, nullptr, 100, onTrackbar);

        struct Dataset
        {
            std::vector<cv::Mat> slices;
            int start, end;
        };

        // 用智能指针管理 Dataset，保证 userdata 指针在 waitKey() 期间不会被释放
        auto* dataset = new Dataset{ std::vector<cv::Mat>(slices.begin() + 3, slices.end() - 3), 3, static_cast<int>(slices.size() - 3) };
        std::cout << ">> " << dataset << "\n";

        // 创建窗口
        cv::namedWindow("debug", cv::WINDOW_NORMAL);

        // 创建滑动条，使用 lambda
        cv::createTrackbar(
            "Slice", "debug", nullptr, slices.size() - 1, [](int pos, void* userdata) {
                auto* set = static_cast<Dataset*>(userdata);
                std::cout << userdata << "\n";
                if (set && pos >= set->start && pos < set->end)
                    cv::imshow("debug", set->slices[pos - set->start]);
            },
            dataset);

        // 显示初始图像
        cv::imshow("debug", slices[0]);

        // 等待退出
        int key = cv::waitKey();

        cv::destroyWindow("debug");

        delete dataset;

        if (key == 27)
            break;
    }

    return 0;
}
