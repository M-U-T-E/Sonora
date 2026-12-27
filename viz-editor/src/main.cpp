#include "AudioPipeline.h"
#include "LiveBridge.h"
#include "MaskPainter.h"
#include "ShaderBuilder.h"
#include "ui/StudioMainWindow.h"
#include "ui/StudioTheme.h"

#include <QApplication>

int main(int argc, char *argv[]) {
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts, true);
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("SonoraAudio"));
    app.setApplicationName(QStringLiteral("SonoraVizEditor"));
    app.setApplicationDisplayName(QStringLiteral("Sonora Visualizer Studio"));

    StudioTheme::apply(app);

    LiveBridge bridge;
    AudioPipeline audio;
    MaskPainter maskPainter;
    ShaderBuilder builder(&bridge);
    builder.setMaskPainter(&maskPainter);

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &builder, &ShaderBuilder::endCleanSession);

    StudioMainWindow win(&builder, &bridge, &audio, &maskPainter);
    win.show();

    return app.exec();
}
