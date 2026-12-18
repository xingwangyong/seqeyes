#include "PulseqOpenController.h"

#include "IPulseqLoadUi.h"
#include "PulseqLoader.h"

#include <QFileInfo>
#include <QDebug>
#include <QStringList>
#include <fstream>

PulseqOpenController::PulseqOpenController(PulseqLoader& loader, IPulseqLoadUi& ui)
    : m_loader(loader),
      m_ui(ui)
{
}

OpenResult PulseqOpenController::openPath(QString candidatePath)
{
    candidatePath = candidatePath.trimmed();
    if (candidatePath.isEmpty())
        return OpenResult::noOp();

    QFileInfo fileInfo(candidatePath);
    const QString normalizedPath = fileInfo.absoluteFilePath();

    if (!fileInfo.exists())
    {
        const QString message = QStringLiteral("File does not exist:\n%1").arg(candidatePath);
        qWarning().noquote() << message;
        if (!m_loader.isSilentMode())
            m_ui.showWarning(QStringLiteral("File Error"), message);
        return OpenResult::warning(QStringLiteral("File Error"), message);
    }

    static const QStringList extensions = {
        QStringLiteral("seq"), QStringLiteral("bseq"), QStringLiteral("seqbin"), QStringLiteral("bin")
    };
    const QString suffix = fileInfo.suffix().toLower();
    QString message;
    if (!fileInfo.isFile() || !extensions.contains(suffix))
    {
        message = QStringLiteral("Please select a .seq, .bseq, .seqbin or .bin file:\n%1").arg(candidatePath);
    }
    else if (suffix == QStringLiteral("bin"))
    {
        // Reject unrelated binary data before the version reader tries the text parser.
        std::ifstream file(normalizedPath.toStdString(), std::ios::binary);
        if (!file)
            message = QStringLiteral("Cannot open file:\n%1").arg(candidatePath);
        else if (!ExternalSequence::hasBinaryHeader(file))
            message = QStringLiteral("Missing Pulseq binary header in file:\n%1").arg(candidatePath);
    }

    if (!message.isEmpty())
    {
        qWarning().noquote() << message;
        if (!m_loader.isSilentMode())
            m_ui.showWarning(QStringLiteral("File Error"), message);
        return OpenResult::warning(QStringLiteral("File Error"), message);
    }

    m_loader.m_sLastOpenDirectory = fileInfo.absolutePath();
    m_loader.saveLastOpenDirectory();

    OpenResult result = m_loader.LoadPulseqFileResult(normalizedPath);
    if (!result.ok)
    {
        qWarning() << "Failed to load file:" << normalizedPath;
        return result;
    }
    m_loadedPath = result.loadedPath;
    m_reopenPath = result.loadedPath;
    return result;
}

OpenResult PulseqOpenController::reopen()
{
    const QString reopenPath = m_reopenPath;
    if (reopenPath.isEmpty())
        return OpenResult::noOp();
    return openPath(reopenPath);
}
