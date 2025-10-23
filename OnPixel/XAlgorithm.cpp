#include "XAlgorithmImpl.h"

GlobalRegister& GlobalRegister::instance()
{
    static GlobalRegister registry;
    return registry;
}

#if !defined(ONPIXEL_LIB)

namespace
{
    template<typename T>
    void registerAlgorithm(const QString& name)
    {
        MetaPtr<XAlgorithm>::registerCreator(name, [name](QObject* p) {
            auto algo = new T(p);
            algo->setObjectName(name);
            return algo;
        });
    }

    const bool registered = []() {
        registerAlgorithm<__cv_adaptive_threshold>("Adaptive Threshold");
        registerAlgorithm<__cv_blur>("Blur");
        registerAlgorithm<__cv_threshold>("Opencv Threshold");
        registerAlgorithm<BlobExtractor>("Blob Extract");
        registerAlgorithm<ShapeSegmenter>("Shape Segmentation");
        return true;
    }();
}

#endif

