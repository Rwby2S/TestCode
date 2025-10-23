#include "Common.h"
#include "XAlgorithmImpl.h"
#include "XProcess.h"

template<typename T>
void registerAlgorithm(const QString& name)
{
    MetaPtr<XAlgorithm>::registerCreator(name, [name](QObject* p) {
        auto algo = new T(p);
        algo->setObjectName(name);
        return algo;
    });
}

void pixel::init()
{
    qRegisterMetaType<XProcess::XState>("XState");
    registerAlgorithm<__cv_adaptive_threshold>("Adaptive Threshold");
    registerAlgorithm<__cv_blur>("Blur");
    registerAlgorithm<__cv_threshold>("Opencv Threshold");
    registerAlgorithm<BlobExtractor>("Blob Extract");
    registerAlgorithm<ShapeSegmenter>("Shape Segmentation");
    registerAlgorithm<AutoLutMapper>("Auto Lut Correction");
    registerAlgorithm<DiffGuassian>("Diff Of GuassianBlur");
}

#if !defined(ONPIXEL_LIB)
#include <QApplication>
#include <QStyleFactory>

#include "PixelEditor.h"
#include "KeyEvent.h"
#include "ProcessDesigner.h"

int main(int argc, char* argv[])
{
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

    // 创建应用程序对象
    QApplication app(argc, argv);

    KeyEventFilter* filter = new KeyEventFilter(qApp); // qApp 是父对象
    qApp->installEventFilter(filter);

    // 设置应用程序使用的样式（可选：Fusion, Windows, etc.）
    app.setStyle(QStyleFactory::create("Fusion"));

    //ProcessDesigner designer;
    //designer.show();
    //designer.addScene(QImage("lenna.png"), "lenna");

    PixelEditor win;
    QObject::connect(filter, &KeyEventFilter::shortcutTriggered, &win, &PixelEditor::handleShortcut);
    win.show();
    win.setScene(QImage("lenna.png"), "lenna");

    return app.exec();
}
#else
#include <windows.h>

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID)
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
        pixel::init(); // 自动注册所有类型

    return TRUE;
}

#endif
