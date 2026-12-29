/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

struct sqlite3;

namespace starstudio
{

struct CatalogEntry
{
    std::string name;
    std::string longName;
    std::string catalogId;
    std::string typeLabel;
    double raDeg = 0.0;
    double decDeg = 0.0;
    double magnitude = 99.0;
    std::string raText;
    std::string decText;
};

class CatalogStore
{
    public:
        CatalogStore() = default;
        ~CatalogStore();

        CatalogStore(const CatalogStore &) = delete;
        CatalogStore &operator=(const CatalogStore &) = delete;

        [[nodiscard]] std::expected<void, std::string> open(const std::filesystem::path &kscatPath);
        [[nodiscard]] bool isOpen() const
        {
            return m_db != nullptr;
        }
        [[nodiscard]] std::vector<CatalogEntry> search(std::string_view query, int limit = 25) const;

        [[nodiscard]] static std::string formatRa(double raDeg);
        [[nodiscard]] static std::string formatDec(double decDeg);
        [[nodiscard]] static std::string typeLabelForCode(int typeCode);

    private:
        sqlite3 *m_db = nullptr;
};

} // namespace starstudio
