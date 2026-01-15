#ifndef BMGHANDLER_H
#define BMGHANDLER_H

#include <QString>
#include <vector>
#include <QByteArray>
#include <QtEndian>

// PHẢI INCLUDE FILE NÀY, KHÔNG ĐƯỢC VIẾT LẠI STRUCT
#include "translationmodel.h"

// --- NẾU CÒN ĐOẠN DƯỚI ĐÂY THÌ XÓA NGAY ---
// struct TranslationEntry {
//     QString id;
//     QString original;
//     QString translated;
// };
// ------------------------------------------

class BmgHandler {
    // ... code class giữ nguyên
public:
    BmgHandler();
    std::vector<TranslationEntry> loadBmg(const QString &filePath);
    std::vector<TranslationEntry> loadBmgFromData(const QByteArray &data);
    QByteArray encodeText(const QString &text);

private:
    QString sanitizeText(const QByteArray &data);
};

#endif // BMGHANDLER_H
