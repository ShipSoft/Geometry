// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include <cmath>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sqlite3.h>
#include <string>
#include <string_view>
#include <vector>

class GeometryValidator {
   private:
    sqlite3* m_db;

   public:
    explicit GeometryValidator(const std::string& dbFile) : m_db(nullptr) {
        const int rc = sqlite3_open_v2(dbFile.c_str(), &m_db, SQLITE_OPEN_READONLY, nullptr);
        if (rc) {
            std::cerr << "Can't open database: " << sqlite3_errmsg(m_db) << '\n';
            sqlite3_close(m_db);
            m_db = nullptr;
        }
    }

    ~GeometryValidator() {
        if (m_db) {
            sqlite3_close(m_db);
        }
    }

    bool isValid() const { return m_db != nullptr; }

    /// Prints the report. Returns false if the database could not be opened, a
    /// required table is missing, or it holds no volumes.
    bool validateGeometry() {
        if (!isValid()) {
            std::cerr << "Database not available" << '\n';
            return false;
        }

        std::cout << "=== SHiP Geometry Validation Report ===" << '\n';
        std::cout << '\n';

        printIdentity();

        // Check database structure
        bool ok = checkDatabaseStructure();

        // Extract and display key geometry information
        ok = extractVolumeInformation() && ok;
        extractMaterialInformation();
        extractPositionInformation();

        std::cout << '\n';
        std::cout << "=== Validation Summary ===" << '\n';
        std::cout << "Validation: " << (ok ? "OK" : "FAILED") << '\n';
        std::cout << "For detailed GDML comparison, use external tools like:" << '\n';
        std::cout << "- ROOT's TGeoManager::Export() method" << '\n';
        std::cout << "- Geant4's GDML export functionality" << '\n';
        std::cout << "- Custom GDML writer based on database content" << '\n';
        return ok;
    }

    /**
     * Check that the tracker stations in the tree were also published for
     * ACTS. A selection of subsystems may hold only some of them. A .db written without passing a
     * SHiP::geometry::Publishers to the build and on to the writer has the
     * stations but not the table.
     * Returns false if the table or the key of a station in the tree is
     * missing, or if a query fails.
     */
    [[nodiscard]] bool checkPublishedVolumes() {
        std::cout << '\n' << "--- Published Volumes Check ---" << '\n';
        if (!isValid()) {
            return false;
        }
        // A failed query must not pass for "no stations", which would skip
        // the check on a database that could not be read.
        std::vector<std::string> stations;
        for (int i = 1; i <= kTrackerStations; ++i) {
            const std::optional<bool> found = hasLogVol(stationKey(i));
            if (!found) {
                return false;
            }
            if (*found) {
                stations.push_back(stationKey(i));
            }
        }
        if (stations.empty()) {
            std::cout << "Tracker stations not built; nothing to check" << '\n';
            return true;
        }
        const std::string table = "PublishedFullPhysVols_Trackers";
        if (!tableExists("FullPhysVols") || !tableExists(table)) {
            std::cout << "✗ Table " << table << " missing" << '\n';
            return false;
        }
        bool ok = true;
        for (const std::string& key : stations) {
            const std::optional<bool> found =
                hasRow("SELECT 1 FROM " + table + " WHERE key = ?", key);
            if (!found) {
                ok = false;
            } else if (*found) {
                std::cout << "✓ " << key << " published" << '\n';
            } else {
                std::cout << "✗ " << key << " not published" << '\n';
                ok = false;
            }
        }
        return ok;
    }

   private:
    static constexpr int kTrackerStations = 4;

    // The name, and the published key, of tracker station @p i (1-based).
    static std::string stationKey(int i) { return "/SHiP/trackers/station_" + std::to_string(i); }

    // Prepare @p sql into @p stmt. sqlite3 is given the length, so @p sql need
    // not be null-terminated.
    bool prepare(std::string_view sql, sqlite3_stmt** stmt) {
        return sqlite3_prepare_v2(m_db, sql.data(), static_cast<int>(sql.size()), stmt, nullptr) ==
               SQLITE_OK;
    }

    // Bind @p value to parameter @p index of @p stmt; sqlite3 keeps a copy.
    // False if sqlite3 refuses it (e.g. out of memory or a bad index).
    static bool bindText(sqlite3_stmt* stmt, int index, std::string_view value) {
        return sqlite3_bind_text(stmt, index, value.data(), static_cast<int>(value.size()),
                                 SQLITE_TRANSIENT) == SQLITE_OK;
    }

    std::optional<bool> hasLogVol(std::string_view name) {
        return hasRow("SELECT 1 FROM LogVols WHERE name = ?", name);
    }

    // Whether @p sql, with @p value bound to its one parameter, returns a row;
    // nullopt (after printing the error) if the query fails.
    std::optional<bool> hasRow(std::string_view sql, std::string_view value) {
        sqlite3_stmt* stmt = nullptr;
        std::optional<bool> found;
        if (prepare(sql, &stmt) && bindText(stmt, 1, value)) {
            const int rc = sqlite3_step(stmt);
            if (rc == SQLITE_ROW || rc == SQLITE_DONE) {
                found = rc == SQLITE_ROW;
            }
        }
        if (!found) {
            std::cout << "✗ Query failed: " << sqlite3_errmsg(m_db) << '\n';
        }
        sqlite3_finalize(stmt);
        return found;
    }

    int countRecords(std::string_view tableName) {
        const std::string sql = std::string{"SELECT COUNT(*) FROM "}.append(tableName);
        sqlite3_stmt* stmt = nullptr;
        int count = 0;

        if (prepare(sql, &stmt)) {
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                count = sqlite3_column_int(stmt, 0);
            }
        }
        sqlite3_finalize(stmt);
        return count;
    }

    bool tableExists(std::string_view tableName) {
        constexpr std::string_view sql =
            "SELECT name FROM sqlite_master WHERE type='table' AND name=?";
        sqlite3_stmt* stmt = nullptr;
        bool exists = false;

        if (prepare(sql, &stmt) && bindText(stmt, 1, tableName)) {
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                exists = true;
            }
        }
        sqlite3_finalize(stmt);
        return exists;
    }

    // Which commit and configuration the file holds, as build_geometry recorded
    // it (GeometryIdentity.h).
    void printIdentity() {
        std::cout << "--- Geometry Identity ---" << '\n';
        if (!tableExists("SHiPGeometryIdentity")) {
            std::cout << "Not recorded" << '\n' << '\n';
            return;
        }
        sqlite3_stmt* stmt = nullptr;
        if (prepare("SELECT key, value FROM SHiPGeometryIdentity ORDER BY rowid", &stmt)) {
            // sqlite3_column_text() is null for a NULL value, which cannot be
            // streamed. Its unsigned char text streams as a string as it is.
            const auto print = [](const unsigned char* text) {
                if (text != nullptr) {
                    std::cout << text;
                } else {
                    std::cout << "NULL";
                }
            };
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                print(sqlite3_column_text(stmt, 0));
                std::cout << ": ";
                print(sqlite3_column_text(stmt, 1));
                std::cout << '\n';
            }
        }
        sqlite3_finalize(stmt);
        std::cout << '\n';
    }

    bool checkDatabaseStructure() {
        std::cout << "--- Database Structure Check ---" << '\n';
        bool ok = true;

        // Check essential tables exist
        const std::string requiredTables[] = {"LogVols",           "PhysVols",   "Materials",
                                              "Elements",          "Shapes_Box", "Shapes_Tube",
                                              "ChildrenPositions", "RootVolume"};

        for (const auto& table : requiredTables) {
            if (tableExists(table)) {
                std::cout << "✓ Table " << table << " exists" << '\n';
            } else {
                std::cout << "✗ Table " << table << " missing" << '\n';
                ok = false;
            }
        }
        return ok;
    }

    bool extractVolumeInformation() {
        std::cout << '\n' << "--- Volume Information ---" << '\n';

        const int logvolCount = countRecords("LogVols");
        const int physvolCount = countRecords("PhysVols");

        std::cout << "Total logical volumes: " << logvolCount << '\n';
        std::cout << "Total physical volumes: " << physvolCount << '\n';
        const bool ok = logvolCount > 0 && physvolCount > 0;
        if (!ok) {
            std::cout << "✗ The database holds no volumes" << '\n';
        }

        // Show first few volumes as examples
        std::cout << '\n' << "Sample logical volumes:" << '\n';
        std::cout << std::setw(20) << "Name" << std::setw(15) << "Shape Type" << std::setw(15)
                  << "Material ID" << '\n';
        std::cout << std::string(50, '-') << '\n';

        const std::string sql =
            "SELECT id, name, shapeId, shapeType, materialId FROM LogVols LIMIT 10";
        sqlite3_stmt* stmt;

        if (prepare(sql, &stmt)) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                const char* name = (const char*)sqlite3_column_text(stmt, 1);
                const char* shapeType = (const char*)sqlite3_column_text(stmt, 3);
                const int materialId = sqlite3_column_int(stmt, 4);

                std::cout << std::setw(20) << (name ? name : "NULL") << std::setw(15)
                          << (shapeType ? shapeType : "NULL") << std::setw(15) << materialId
                          << '\n';
            }
        }
        sqlite3_finalize(stmt);
        return ok;
    }

    void extractMaterialInformation() {
        std::cout << '\n' << "--- Material Information ---" << '\n';

        const int materialCount = countRecords("Materials");
        const int elementCount = countRecords("Elements");

        std::cout << "Total materials: " << materialCount << '\n';
        std::cout << "Total elements: " << elementCount << '\n';

        // Show materials
        std::cout << '\n' << "Materials:" << '\n';
        std::cout << std::setw(20) << "Name" << std::setw(15) << "Density" << '\n';
        std::cout << std::string(35, '-') << '\n';

        const std::string sql = "SELECT id, name, density FROM Materials";
        sqlite3_stmt* stmt;

        if (prepare(sql, &stmt)) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                const char* name = (const char*)sqlite3_column_text(stmt, 1);
                const double density = sqlite3_column_double(stmt, 2);

                std::cout << std::setw(20) << (name ? name : "NULL") << std::setw(15) << density
                          << '\n';
            }
        }
        sqlite3_finalize(stmt);
    }

    void extractPositionInformation() {
        std::cout << '\n' << "--- Position Information ---" << '\n';

        const int positionCount = countRecords("ChildrenPositions");
        const int transformCount = countRecords("Transforms");

        std::cout << "Total position records: " << positionCount << '\n';
        std::cout << "Total transforms: " << transformCount << '\n';

        // Show some position data
        std::cout << '\n' << "Sample positions (first 5):" << '\n';
        std::cout << std::setw(15) << "Parent ID" << std::setw(15) << "Child ID" << std::setw(15)
                  << "Child Type" << '\n';
        std::cout << std::string(45, '-') << '\n';

        const std::string sql =
            "SELECT parentId, parentType, childId, parentCopyNumber, childPos, childType FROM "
            "ChildrenPositions LIMIT 5";
        sqlite3_stmt* stmt;

        if (prepare(sql, &stmt)) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                const int parentId = sqlite3_column_int(stmt, 0);
                const int childId = sqlite3_column_int(stmt, 2);
                const char* childType = (const char*)sqlite3_column_text(stmt, 5);

                std::cout << std::setw(15) << parentId << std::setw(15) << childId << std::setw(15)
                          << (childType ? childType : "NULL") << '\n';
            }
        }
        sqlite3_finalize(stmt);
    }
};

int main(int argc, char* argv[]) {
    std::string dbFile = "ship_geometry.db";
    if (argc > 1) {
        dbFile = argv[1];
    }

    try {
        GeometryValidator validator(dbFile);
        const bool ok = validator.validateGeometry();
        if (!validator.checkPublishedVolumes()) {
            std::cerr << "Error: published volumes are missing from " << dbFile << '\n';
            return 1;
        }

        std::cout << '\n';
        std::cout << "Note: For full GDML export, consider implementing a custom" << '\n';
        std::cout << "GDML writer that traverses the database and generates XML." << '\n';
        std::cout << "The database contains all necessary geometric information." << '\n';
        if (!ok) {
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
