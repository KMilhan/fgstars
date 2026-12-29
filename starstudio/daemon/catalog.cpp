/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "catalog.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <sqlite3.h>

namespace starstudio
{
namespace
{
std::string compactUpper(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (const unsigned char c : text)
    {
        if (!std::isspace(c))
            out.push_back(static_cast<char>(std::toupper(c)));
    }
    return out;
}

std::string safeColumnText(sqlite3_stmt *stmt, int col)
{
    const auto *raw = sqlite3_column_text(stmt, col);
    return raw ? std::string(reinterpret_cast<const char *>(raw)) : std::string{};
}
} // namespace

CatalogStore::~CatalogStore()
{
    if (m_db)
        sqlite3_close(m_db);
}

std::expected<void, std::string> CatalogStore::open(const std::filesystem::path &kscatPath)
{
    if (m_db)
    {
        sqlite3_close(m_db);
        m_db = nullptr;
    }

    if (!std::filesystem::exists(kscatPath))
        return std::unexpected(std::format("catalog file not found: {}", kscatPath.string()));

    const int rc = sqlite3_open_v2(kscatPath.c_str(), &m_db, SQLITE_OPEN_READONLY, nullptr);
    if (rc != SQLITE_OK)
    {
        std::string err = m_db ? sqlite3_errmsg(m_db) : "unable to open sqlite database";
        if (m_db)
        {
            sqlite3_close(m_db);
            m_db = nullptr;
        }
        return std::unexpected(std::move(err));
    }
    return {};
}

std::string CatalogStore::formatRa(double raDeg)
{
    double hours = std::fmod(raDeg, 360.0) / 15.0;
    if (hours < 0.0)
        hours += 24.0;
    const int h = static_cast<int>(hours);
    const double remM = (hours - h) * 60.0;
    const int m = static_cast<int>(remM);
    const int s = static_cast<int>(std::round((remM - m) * 60.0));
    return std::format("{:02d}h {:02d}m {:02d}s", h, m, std::min(s, 59));
}

std::string CatalogStore::formatDec(double decDeg)
{
    const char sign = decDeg < 0.0 ? '-' : '+';
    const double absDeg = std::abs(decDeg);
    const int d = static_cast<int>(absDeg);
    const double remM = (absDeg - d) * 60.0;
    const int m = static_cast<int>(remM);
    const int s = static_cast<int>(std::round((remM - m) * 60.0));
    return std::format("{}{:02d}° {:02d}' {:02d}\"", sign, d, m, std::min(s, 59));
}

std::string CatalogStore::typeLabelForCode(int typeCode)
{
    switch (typeCode)
    {
        case 3:
            return "Open Cluster";
        case 4:
            return "Globular Cluster";
        case 5:
            return "Nebula";
        case 6:
            return "Planetary Nebula";
        case 7:
            return "Supernova Remnant";
        case 8:
            return "Galaxy";
        case 13:
            return "Asterism";
        case 14:
            return "Galaxy Cluster";
        case 15:
            return "Dark Nebula";
        case 18:
            return "Dark Nebula";
        default:
            return "Deep-Sky Object";
    }
}

std::vector<CatalogEntry> CatalogStore::search(std::string_view query, int limit) const
{
    std::vector<CatalogEntry> results;
    if (!m_db)
        return results;

    const int clampedLimit = std::clamp(limit, 1, 100);
    const std::string trimmed(query);
    const std::string compact = compactUpper(query);

    const char *sql = nullptr;
    if (compact.empty())
    {
        sql = "SELECT name, long_name, catalog_identifier, type, ra, dec, magnitude "
              "FROM cat WHERE name LIKE 'M %' AND magnitude IS NOT NULL AND magnitude < 12.0 "
              "ORDER BY magnitude ASC LIMIT ?1;";
    }
    else
    {
        sql = "SELECT name, long_name, catalog_identifier, type, ra, dec, magnitude "
              "FROM cat "
              "WHERE UPPER(REPLACE(name, ' ', '')) LIKE ?1 "
              "   OR UPPER(REPLACE(catalog_identifier, ' ', '')) LIKE ?1 "
              "   OR UPPER(long_name) LIKE ?2 "
              "ORDER BY "
              "  CASE "
              "    WHEN UPPER(REPLACE(name, ' ', '')) = ?3 THEN 0 "
              "    WHEN UPPER(REPLACE(name, ' ', '')) LIKE ?4 THEN 1 "
              "    WHEN UPPER(long_name) LIKE ?5 THEN 2 "
              "    ELSE 3 "
              "  END, "
              "  COALESCE(magnitude, 99.0) ASC "
              "LIMIT ?6;";
    }

    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK)
        return results;

    if (compact.empty())
    {
        sqlite3_bind_int(stmt, 1, clampedLimit);
    }
    else
    {
        const std::string compactContains = "%" + compact + "%";
        std::string upperQuery;
        upperQuery.reserve(trimmed.size());
        for (const unsigned char c : trimmed)
            upperQuery.push_back(static_cast<char>(std::toupper(c)));
        const std::string textContains = "%" + upperQuery + "%";
        const std::string compactPrefix = compact + "%";
        const std::string textPrefix = upperQuery + "%";

        sqlite3_bind_text(stmt, 1, compactContains.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, textContains.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, compact.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, compactPrefix.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 5, textPrefix.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 6, clampedLimit);
    }

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        CatalogEntry entry;
        entry.name = safeColumnText(stmt, 0);
        entry.longName = safeColumnText(stmt, 1);
        entry.catalogId = safeColumnText(stmt, 2);
        entry.typeLabel = typeLabelForCode(sqlite3_column_int(stmt, 3));
        entry.raDeg = sqlite3_column_double(stmt, 4);
        entry.decDeg = sqlite3_column_double(stmt, 5);
        entry.magnitude = sqlite3_column_type(stmt, 6) == SQLITE_NULL ? 99.0 : sqlite3_column_double(stmt, 6);
        entry.raText = formatRa(entry.raDeg);
        entry.decText = formatDec(entry.decDeg);
        results.push_back(std::move(entry));
    }

    sqlite3_finalize(stmt);
    return results;
}

} // namespace starstudio
