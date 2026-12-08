#define _D2VARS_H

#include "DLLmain.h"
#include "D2Client.h"
#include "EnvTxt.h"

//  EnvTxt.cpp -- reader for tab-separated tables, for the dynamic-environment extensions. Not part of the original D2Client.dll.

static const char szEnvTxtCpp[] = "EnvTxt.cpp";

static D2EnvTxtTableStrc *ENVTXT_Parse(char *pBuffer, uint32_t dwSize);

static char ENVTXT_ToLower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static int32_t ENVTXT_EqualsNoCase(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (ENVTXT_ToLower(*a) != ENVTXT_ToLower(*b))
            return 0;
        ++a;
        ++b;
    }
    return *a == *b;
}

//  Counts the cells of the line starting at p, up to (not including) the line end.
static int32_t ENVTXT_CountCells(const char *p, const char *pEnd)
{
    int32_t nCells = 1;
    while (p < pEnd && *p != '\n' && *p != '\r')
    {
        if (*p == '\t')
            ++nCells;
        ++p;
    }
    return nCells;
}

D2EnvTxtTableStrc *ENVTXT_Load(const char *szPath)
{
    void *hFile;
    uint32_t dwSizeHigh;
    uint32_t dwSize;
    char *pBuffer;

    if (!ARCHIVE_OpenFileOrTrace(D2WIN_GetArchive(), szPath, &hFile, 1))
        return nullptr;

    dwSize = ARCHIVE_GetFileSize(D2WIN_GetArchive(), hFile, &dwSizeHigh);
    pBuffer = (char *)FOG_Alloc((int32_t)dwSize + 2, szEnvTxtCpp, __LINE__, 0);
    if (!pBuffer)
    {
        ARCHIVE_CloseFile(D2WIN_GetArchive(), hFile);
        return nullptr;
    }

    ARCHIVE_ReadFile(D2WIN_GetArchive(), hFile, pBuffer, dwSize);
    ARCHIVE_CloseFile(D2WIN_GetArchive(), hFile);
    return ENVTXT_Parse(pBuffer, dwSize);
}

D2EnvTxtTableStrc *ENVTXT_LoadFromMemory(const char *szText)
{
    uint32_t dwSize;
    char *pBuffer;

    dwSize = (uint32_t)strlen(szText);
    pBuffer = (char *)FOG_Alloc((int32_t)dwSize + 2, szEnvTxtCpp, __LINE__, 0);
    if (!pBuffer)
        return nullptr;

    memcpy(pBuffer, szText, dwSize);
    return ENVTXT_Parse(pBuffer, dwSize);
}

//  Takes ownership of pBuffer, which holds dwSize bytes of text and has room for two more.
static D2EnvTxtTableStrc *ENVTXT_Parse(char *pBuffer, uint32_t dwSize)
{
    char *p;
    char *pEnd;
    int32_t nLines;
    int32_t nColumns;
    int32_t nRow;
    int32_t nColumn;
    D2EnvTxtTableStrc *pTable;

    pBuffer[dwSize] = '\n';
    pBuffer[dwSize + 1] = 0;
    pEnd = pBuffer + dwSize + 1;

    nColumns = ENVTXT_CountCells(pBuffer, pEnd);

    nLines = 0;
    for (p = pBuffer; p < pEnd; ++p)
    {
        if (*p == '\n')
            ++nLines;
    }

    pTable = (D2EnvTxtTableStrc *)FOG_Alloc(sizeof(D2EnvTxtTableStrc), szEnvTxtCpp, __LINE__, 0);
    pTable->pBuffer = pBuffer;
    pTable->nColumns = nColumns;
    pTable->nRows = 0;
    pTable->ppHeader = (const char **)FOG_Alloc(sizeof(char *) * nColumns, szEnvTxtCpp, __LINE__, 0);
    pTable->ppCells = (const char **)FOG_Alloc(sizeof(char *) * nColumns * (nLines > 0 ? nLines : 1), szEnvTxtCpp, __LINE__, 0);

    //  Split in place. Row -1 is the header.
    p = pBuffer;
    nRow = -1;
    while (p < pEnd)
    {
        const char **ppRow;
        char *pLineEnd;

        pLineEnd = p;
        while (pLineEnd < pEnd && *pLineEnd != '\n')
            ++pLineEnd;

        //  Skip blank lines.
        if (pLineEnd == p || (pLineEnd == p + 1 && *p == '\r'))
        {
            p = pLineEnd + 1;
            continue;
        }

        ppRow = (nRow < 0) ? pTable->ppHeader : &pTable->ppCells[nRow * nColumns];
        for (nColumn = 0; nColumn < nColumns; ++nColumn)
            ppRow[nColumn] = "";

        nColumn = 0;
        ppRow[0] = p;
        while (p < pLineEnd)
        {
            if (*p == '\t')
            {
                *p = 0;
                ++nColumn;
                if (nColumn < nColumns)
                    ppRow[nColumn] = p + 1;
            }
            else if (*p == '\r')
            {
                *p = 0;
            }
            ++p;
        }
        *pLineEnd = 0;
        p = pLineEnd + 1;

        if (nRow >= 0 && (!*ppRow[0] || ENVTXT_EqualsNoCase(ppRow[0], "Expansion")))
            continue;

        ++nRow;
    }

    pTable->nRows = nRow > 0 ? nRow : 0;
    return pTable;
}

void ENVTXT_Free(D2EnvTxtTableStrc *pTable)
{
    if (!pTable)
        return;

    FOG_Free(pTable->ppCells, szEnvTxtCpp, __LINE__, 0);
    FOG_Free(pTable->ppHeader, szEnvTxtCpp, __LINE__, 0);
    FOG_Free(pTable->pBuffer, szEnvTxtCpp, __LINE__, 0);
    FOG_Free(pTable, szEnvTxtCpp, __LINE__, 0);
}

int32_t ENVTXT_FindColumn(const D2EnvTxtTableStrc *pTable, const char *szName)
{
    int32_t i;

    if (!pTable)
        return -1;

    for (i = 0; i < pTable->nColumns; ++i)
    {
        if (ENVTXT_EqualsNoCase(pTable->ppHeader[i], szName))
            return i;
    }
    return -1;
}

const char *ENVTXT_GetString(const D2EnvTxtTableStrc *pTable, int32_t nRow, int32_t nColumn)
{
    if (!pTable || nRow < 0 || nRow >= pTable->nRows || nColumn < 0 || nColumn >= pTable->nColumns)
        return "";

    return pTable->ppCells[nRow * pTable->nColumns + nColumn];
}

int32_t ENVTXT_GetInt(const D2EnvTxtTableStrc *pTable, int32_t nRow, int32_t nColumn, int32_t nDefault)
{
    const char *szCell;
    int32_t nValue;
    int32_t bNegative;

    szCell = ENVTXT_GetString(pTable, nRow, nColumn);
    while (*szCell == ' ')
        ++szCell;
    if (!*szCell)
        return nDefault;

    bNegative = 0;
    if (*szCell == '-')
    {
        bNegative = 1;
        ++szCell;
    }

    if (*szCell < '0' || *szCell > '9')
        return nDefault;

    nValue = 0;
    while (*szCell >= '0' && *szCell <= '9')
    {
        nValue = nValue * 10 + (*szCell - '0');
        ++szCell;
    }
    return bNegative ? -nValue : nValue;
}

int32_t ENVTXT_GetIntByName(const D2EnvTxtTableStrc *pTable, int32_t nRow, const char *szColumn, int32_t nDefault)
{
    return ENVTXT_GetInt(pTable, nRow, ENVTXT_FindColumn(pTable, szColumn), nDefault);
}

const char *ENVTXT_GetStringByName(const D2EnvTxtTableStrc *pTable, int32_t nRow, const char *szColumn)
{
    return ENVTXT_GetString(pTable, nRow, ENVTXT_FindColumn(pTable, szColumn));
}
