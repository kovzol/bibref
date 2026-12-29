#include "visualizewindow.h"
#include "settings.h"
#include "gv-export.h"

#include <QtSvg>
#include <QSvgWidget>
#include <QtWidgets>
#ifdef USE_WEBENGINE
#include <QWebEngineView>
#include <QWebEngineSettings>
#endif // USE_WEBENGINE

#include <boost/algorithm/string/replace.hpp>
#include <iostream>
#include <string>
#include <graphviz/cdt.h>
#include <graphviz/cgraph.h>
#include <graphviz/gvc.h>
#include <graphviz/gvplugin.h>
#include <graphviz/graphviz_version.h>
#if GVPLUGIN_VERSION==8
#define GVRENDERDATA_SIZE size_t
#else
#define GVRENDERDATA_SIZE unsigned int
#endif

using namespace std;

VisualizeWindow::VisualizeWindow(QWidget *parent, string input)
    : QMainWindow(parent)
{
    this->setAttribute(::Qt::WA_DeleteOnClose);
    QSettings settings;
    bool diagramHtml = settings.value("Application/diagramHtml", defaultDiagramHtml).toBool();
#ifndef USE_WEBENGINE
    diagramHtml = false;
#endif
    if (!diagramHtml) {
        tile = new QSvgWidget(this);
        setCentralWidget(tile);
    }

    string svg_s = string(gv_export(input, "svg"));

    // This is used only for diagramHtml (at the moment):
    int widthPosS = svg_s.find("<svg width=\"") + 12;
    int widthPosE = svg_s.find("\" height=\"");
    int heightPosS = widthPosE + 10;
    int heightPosE = svg_s.find("\"\n viewBox=\"");
    // Subtract 2 to trim "pt":
    string widthS = svg_s.substr(widthPosS, widthPosE - widthPosS - 2);
    string heightS = svg_s.substr(heightPosS, heightPosE - heightPosS - 2);
    width = stoi(widthS) * 1.4; // a bit higher than 1.3333 (1 pt = 1.3333 px)
    height = stoi(heightS) * 1.5; // slightly higher than 1.3333

    if
#ifdef USE_WEBENGINE
    (!diagramHtml)
#else
    (true)
#endif
        {
        // QtSvg may not resolve Graphviz's "Times,serif" family list properly.
#ifdef __EMSCRIPTEN__
        const QString diagramFont = "Liberation Serif";
#else
        const QFontDatabase fontDatabase;
        const QStringList availableFonts = fontDatabase.families();
        const QStringList preferredFonts = {
            "Times New Roman", "Times", "Nimbus Roman", "Liberation Serif",
            "Noto Serif", "DejaVu Serif"
        };
        QString diagramFont = "serif";
        for (const QString &font : preferredFonts) {
            if (availableFonts.contains(font, Qt::CaseInsensitive)) {
                diagramFont = font;
                break;
            }
        }
#endif
        boost::replace_all(svg_s, "font-family=\"Times,serif\"",
                           "font-family=\"" + diagramFont.toStdString() + "\"");
        tile->load(QByteArray::fromStdString(svg_s));
        tile->renderer()->setAspectRatioMode(Qt::KeepAspectRatio);
    } else {
#ifdef USE_WEBENGINE
        // Don't show hints with single spaces:
        boost::replace_all(svg_s, "<a xlink:title=\" \">", "<a><title></title>");
        QTemporaryFile file;
        file.setFileTemplate("diagram-XXXXXX.html");
        file.setAutoRemove(false);
        if (file.open()) {
            QString fileName = file.fileName();
            file.write("<center>\n"); // This is not valid HTML, but works...
            file.write(svg_s.c_str());
            file.write("</center>\n"); // This is not valid HTML, but works...
            file.flush();
            QWebEngineView *view = new QWebEngineView(this);
            QString fn = QDir::currentPath()
                        + "/" + fileName;
            connect(view, &QWebEngineView::loadFinished, this, [=](){
                QDir dir;
                dir.remove(fileName); // remove the temporary file when the web page is loaded
            });
            view->setUrl(QUrl::fromLocalFile(fn));
            int size = settings.value("Application/fontsize", defaultFontSize).toInt();
            double zoomFactor = size/defaultFontSize;
            view->setZoomFactor(zoomFactor);
            width *= zoomFactor;
            height *= zoomFactor;
            view->resize(width, height);
            view->setContextMenuPolicy(Qt::NoContextMenu);
            view->setToolTipDuration(0);
            view->show();
            // setCentralWidget(view->focusWidget());
        } // else: raise an exception, TODO
#endif // USE_WEBENGINE
    }
}
