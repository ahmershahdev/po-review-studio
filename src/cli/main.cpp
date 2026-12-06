#include "clirunner.h"

#include <KLocalizedString>

#include <QCoreApplication>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(u"po-review-check"_s);
    QCoreApplication::setApplicationVersion(u"0.1.0"_s);
    KLocalizedString::setApplicationDomain("poreviewstudio");

    QTextStream out(stdout);
    QTextStream err(stderr);
    const int code = runCli(QCoreApplication::arguments(), out, err);
    out.flush();
    err.flush();
    return code;
}
