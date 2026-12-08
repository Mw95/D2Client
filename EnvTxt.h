//  EnvTxt.h -- a small reader for tab-separated tables (the .txt format of data\global\excel), used by the dynamic-environment
//  extensions (Weather.txt, LevelEnv.txt). Not part of the original D2Client.dll.
//
//  A table is read whole through ARCHIVE_LoadFile, so it comes from the MPQs or, with -direct, from the disk. The first line names the
//  columns; each later line is a row. Columns are looked up by name, case-insensitively, so a modder may reorder them or add columns of
//  their own. A row whose first cell is empty or is the word "Expansion" is skipped, as D2Common's own compiler skips it. Cells are kept as
//  pointers into the loaded buffer, which is owned by the table.
#pragma once

#include <cstdint>

struct D2EnvTxtTableStrc
{
    char *pBuffer;             //  the file, with every tab and line end replaced by a terminator
    const char **ppCells;      //  nRows * nColumns cell pointers, row-major; the header row is not among them
    const char **ppHeader;     //  nColumns column names
    int32_t nRows;
    int32_t nColumns;
};

//  Loads szPath (e.g. "DATA\\GLOBAL\\EXCEL\\Weather.txt"). Returns nullptr, quietly, when the file is not there.
D2EnvTxtTableStrc *ENVTXT_Load(const char *szPath);

//  Parses a copy of szText, a whole table as a string (the compiled-in defaults).
D2EnvTxtTableStrc *ENVTXT_LoadFromMemory(const char *szText);
void ENVTXT_Free(D2EnvTxtTableStrc *pTable);

//  The index of a column, or -1.
int32_t ENVTXT_FindColumn(const D2EnvTxtTableStrc *pTable, const char *szName);

//  A cell, "" for a missing column or row.
const char *ENVTXT_GetString(const D2EnvTxtTableStrc *pTable, int32_t nRow, int32_t nColumn);

//  A cell as an integer; nDefault when it is empty or the column is missing.
int32_t ENVTXT_GetInt(const D2EnvTxtTableStrc *pTable, int32_t nRow, int32_t nColumn, int32_t nDefault);

//  Both lookups at once, by column name.
int32_t ENVTXT_GetIntByName(const D2EnvTxtTableStrc *pTable, int32_t nRow, const char *szColumn, int32_t nDefault);
const char *ENVTXT_GetStringByName(const D2EnvTxtTableStrc *pTable, int32_t nRow, const char *szColumn);
