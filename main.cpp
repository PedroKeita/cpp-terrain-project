#include <QApplication>
#include <QSurfaceFormat>
#include "include/terrain-generator/MainWindow.h"

namespace {
constexpr int kGlMajor = 3;
constexpr int kGlMinor = 3;
constexpr int kMsaaSamples = 4;
}

int main(int argc, char *argv[])
{
    // The terrain view uses GLSL 330 core; the format must be set before QApplication.
    QSurfaceFormat format;
    format.setVersion(kGlMajor, kGlMinor);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setSamples(kMsaaSamples);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);
    QApplication::setOrganizationName("cpp-terrain-project");
    QApplication::setApplicationName("Terrain Sketch");

    MainWindow window;
    window.show();

    return app.exec();
}
