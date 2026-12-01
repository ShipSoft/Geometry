// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration

#include <cmath>
#include <iomanip>
#include <iostream>
#include <sqlite3.h>
#include <string>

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
     * Check that the tracker stations, if they are in the tree, were also
     * published for ACTS. A .db written without a SHiP::geometry::
     * PublishingScope around the build has the stations but not the table.
     * Returns false if the table or any station key is missing.
     */
    [[nodiscard]] bool checkPublishedVolumes() {
        std::cout << '\n' << "--- Published Volumes Check ---" << '\n';
        if (!isValid()) {
            return false;
        }
        if (!hasLogVol("/SHiP/trackers/station_1")) {
            std::cout << "Tracker stations not built; nothing to check" << '\n';
            return true;
        }
        const std::string table = "PublishedFullPhysVols_Trackers";
        if (!tableExists("FullPhysVols") || !tableExists(table)) {
            std::cout << "✗ Table " << table << " missing" << '\n';
            return false;
        }
        bool ok = true;
        for (int i = 1; i <= kTrackerStations; ++i) {
            const std::string key = "/SHiP/trackers/station_" + std::to_string(i);
            if (hasRow("SELECT 1 FROM " + table + " WHERE key = ?", key)) {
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

    bool hasLogVol(const std::string& name) {
        return hasRow("SELECT 1 FROM LogVols WHERE name = ?", name);
    }

    // Whether @p sql, with @p value bound to its one parameter, returns a row.
    bool hasRow(const std::string& sql, const std::string& value) {
        sqlite3_stmt* stmt = nullptr;
        bool found = false;
        if (sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, value.c_str(), -1, SQLITE_TRANSIENT);
            found = sqlite3_step(stmt) == SQLITE_ROW;
        }
        sqlite3_finalize(stmt);
        return found;
    }

    int countRecords(const std::string& tableName) {
        const std::string sql = "SELECT COUNT(*) FROM " + tableName;
        sqlite3_stmt* stmt;
        int count = 0;

        if (sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                count = sqlite3_column_int(stmt, 0);
            }
        }
        sqlite3_finalize(stmt);
        return count;
    }

    bool tableExists(const std::string& tableName) {
        const std::string sql = "SELECT name FROM sqlite_master WHERE type='table' AND name=?";
        sqlite3_stmt* stmt;
        bool exists = false;

        if (sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, tableName.c_str(), -1, SQLITE_STATIC);
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                exists = true;
            }
        }
        sqlite3_finalize(stmt);
        return exists;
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

        if (sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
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

        if (sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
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

        if (sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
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
