#include "bmghandler.h"
#include "tblmanager.h"
#include <QFile>
#include <QDebug>
#include <QStringDecoder>
#include <cstring>
#include <algorithm>
#include <QDataStream>

#pragma pack(push, 1)
struct BmgHeader { char magic[8]; quint32 fileSize; quint32 numSections; quint8 encoding; quint8 pad[15]; };
struct SectionHeader { char magic[4]; quint32 size; };
struct Inf1Header { quint16 entryCount; quint16 entrySize; quint32 groupId; };
#pragma pack(pop)

BmgHandler::BmgHandler() {}

std::vector<TranslationEntry> BmgHandler::loadBmg(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return loadBmgFromData(file.readAll());
}

// =========================================================
// HÀM LOAD (ĐÃ FIX LỖI NHẢY VƯỢT RÀO)
// =========================================================
std::vector<TranslationEntry> BmgHandler::loadBmgFromData(const QByteArray &data) {
    std::vector<TranslationEntry> entries;

    if (data.size() < (int)sizeof(BmgHeader)) return entries;
    const char* rawData = data.constData();
    const BmgHeader* header = reinterpret_cast<const BmgHeader*>(rawData);
    if (strncmp(header->magic, "MESGbmg1", 8) != 0) return entries;

    quint32 numSections = qFromBigEndian(header->numSections);
    quint32 currentOffset = sizeof(BmgHeader);

    const char* inf1Base = nullptr;
    quint16 entryCount = 0;
    quint16 entrySize = 0;
    const char* dat1DataPtr = nullptr;
    quint32 dat1DataSize = 0;

    for (quint32 i = 0; i < numSections; ++i) {
        if (currentOffset + sizeof(SectionHeader) > (quint32)data.size()) break;
        const SectionHeader* secHeader = reinterpret_cast<const SectionHeader*>(rawData + currentOffset);
        quint32 secSize = qFromBigEndian(secHeader->size);

        if (strncmp(secHeader->magic, "INF1", 4) == 0) {
            const Inf1Header* infHeader = reinterpret_cast<const Inf1Header*>(rawData + currentOffset + sizeof(SectionHeader));
            entryCount = qFromBigEndian(infHeader->entryCount);
            entrySize = qFromBigEndian(infHeader->entrySize);
            inf1Base = rawData + currentOffset + sizeof(SectionHeader) + sizeof(Inf1Header);
        }
        else if (strncmp(secHeader->magic, "DAT1", 4) == 0) {
            dat1DataPtr = rawData + currentOffset + sizeof(SectionHeader);
            dat1DataSize = secSize - sizeof(SectionHeader);
        }
        currentOffset += secSize;
    }

    if (!inf1Base || !dat1DataPtr || entrySize == 0) return entries;

    // ĐỌC OFFSET + ATTRIBUTE
    struct TempInfo { quint32 offset; QByteArray attr; };
    QList<TempInfo> infoList;

    for (int i = 0; i < entryCount; ++i) {
        const char* entryPtr = inf1Base + (i * entrySize);
        quint32 offsetVal;
        memcpy(&offsetVal, entryPtr, 4);

        QByteArray attrData(entryPtr + 4, 4);
        infoList.append({ qFromBigEndian(offsetVal), attrData });
    }
    infoList.append({ dat1DataSize, QByteArray() });

    // --- VÒNG LẶP ĐỌC TEXT (FIXED) ---
    for (int i = 0; i < entryCount; ++i) {
        quint32 start = infoList[i].offset;
        quint32 nextStart = infoList[i+1].offset;

        if (start >= dat1DataSize) continue;

        // Tính giới hạn cứng (Bức tường ngăn cách)
        quint32 maxDist = (nextStart > start) ? (nextStart - start) : (dat1DataSize - start);
        if (start + maxDist > dat1DataSize) maxDist = dat1DataSize - start;

        quint32 cursor = 0;
        const quint8* ptr = reinterpret_cast<const quint8*>(dat1DataPtr + start);

        while (cursor < maxDist) {
            if (ptr[cursor] == 0x00) break; // Gặp 00 -> Kết thúc chuẩn -> Break

            if (ptr[cursor] == 0x1A) {
                // Nếu ngay 1A đã sát mép tường -> Dừng
                if (cursor + 1 >= maxDist) { break; }

                quint8 cmd = ptr[cursor+1];
                int skip = 2;

                if (cmd == 0x05) skip = 5;
                else if (cmd == 0x06) skip = 6;
                else if (cmd == 0x07 || cmd == 0x08 || cmd == 0x09) {
                    if (cursor + 2 < maxDist) {
                        quint8 dataLen = ptr[cursor+2];
                        skip = 3 + dataLen;
                    }
                }

                // --- FIX QUAN TRỌNG: CLAMPING (KÌM CƯƠNG) ---
                // Nếu bước nhảy làm con trỏ vượt quá bức tường -> Cắt cụt ngay tại tường
                if (cursor + skip > maxDist) {
                    cursor = maxDist; // Ép về giới hạn
                    break; // Thoát vòng lặp
                }
                // ---------------------------------------------

                cursor += skip;
            } else {
                cursor++;
            }
        }

        // Đảm bảo cursor không bao giờ lớn hơn maxDist
        if (cursor > maxDist) cursor = maxDist;

        QByteArray rawText(dat1DataPtr + start, cursor);
        QString textStr = sanitizeText(rawText);

        TranslationEntry entry;
        entry.id = QString("MSG_%1").arg(i, 4, 16, QChar('0')).toUpper();
        entry.original = textStr;
        entry.translated = "";
        entry.dataOffset = start;
        entry.attributes = infoList[i].attr;

        entries.push_back(entry);
    }
    return entries;
}

QString BmgHandler::sanitizeText(const QByteArray &data) {
    return TblManager::decode(data);
}

QByteArray BmgHandler::encodeText(const QString &inputText) {
    return TblManager::encode(inputText);
}

