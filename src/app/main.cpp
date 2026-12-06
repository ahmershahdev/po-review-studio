#include "mainwindow.h"

#include <KAboutData>
#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("poreviewstudio");
    QIcon icon;
    for (const int size : {16, 32, 48, 64, 128, 256}) {
        icon.addFile(u":/icons/%1-apps-poreviewstudio.png"_s.arg(size));
    }
    QApplication::setWindowIcon(icon);

    KAboutData about(u"poreviewstudio"_s,
                     i18n("PO Review Studio"),
                     u"0.1.0"_s,
                     i18n("Review gettext translation files"),
                     KAboutLicense::GPL_V2,
                     i18n("© 2026 Syed Ahmer Shah"));
    KAboutData::setApplicationData(about);

    QCommandLineParser parser;
    about.setupCommandLine(&parser);
    parser.addPositionalArgument(u"file"_s, i18n("Translation file to open."));
    parser.process(app);
    about.processCommandLine(&parser);

    auto *window = new MainWindow;
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
    if (!parser.positionalArguments().isEmpty()) {
        window->openPath(parser.positionalArguments().constFirst());
    }
    return app.exec();
}
