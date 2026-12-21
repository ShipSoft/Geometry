// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (C) CERN for the benefit of the SHiP Collaboration
//
// Build the SHiP GeoModel geometry and serialise it to a GeoModel SQLite (.db).
//
// Usage:
//   build_geometry [-o <file>] [--config <name>]
//   build_geometry [-o <file>] [--standalone] Name ...
//   build_geometry --list | --list-configs
//
//   build_geometry                          # default configuration   -> ship_geometry.db
//   build_geometry -o out.db                # default configuration   -> out.db
//   build_geometry --config hcal-ship-v1    # that configuration      -> ship_geometry.db
//   build_geometry Target Magnet            # those two, world-placed -> ship_selection.db
//   build_geometry --standalone Calorimeter # on its own, local frame -> Calorimeter.db
//
// Every non-flag token names a subsystem, spelled as --list spells it; the
// output file is set only with -o. Named subsystems are placed in the world at
// the positions their descriptors declare, unless --standalone is given, which
// builds exactly one subsystem on its own at the origin. The configurations
// are defined in Configurations.h.

#include "GeometryIdentity.h"
#include "SHiP/geometry/Configurations.h"
#include "SHiP/geometry/Publishing.h"
#include "SHiP/geometry/SubsystemRegistry.h"
#include "SHiP/geometry/WritePublished.h"

#include <GeoModelDBManager/GMDBManager.h>
#include <GeoModelKernel/GeoPhysVol.h>
#include <GeoModelKernel/GeoVPhysVol.h>
#include <GeoModelWrite/WriteGeoModel.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <ostream>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>
#include <string>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace {

/**
 * @brief Send every log line to stderr.
 *
 * This tool's stdout carries program output (--list), so logs belong on stderr:
 * redirecting the geometry listing must not swallow an error message. spdlog's
 * default logger writes to *stdout*, so it has to be replaced rather than used.
 * The pattern is spdlog's default minus the logger name, which is noise here.
 */
void logToStderr() {
    spdlog::set_default_logger(spdlog::stderr_color_mt("build_geometry"));
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");
}

/// @brief Print how to call the tool. @param out Where to write it.
void printUsage(std::ostream& out) {
    out << "Usage:\n"
           "  build_geometry [-o <file>] [--config <name>]\n"
           "  build_geometry [-o <file>] [--standalone] Name ...\n"
           "  build_geometry --list | --list-configs\n"
           "\n"
           "  -o, --output <file>  Write the geometry here. Defaults to\n"
           "                       ship_geometry.db for the full detector,\n"
           "                       <Name>.db with --standalone, and\n"
           "                       ship_selection.db for a selection.\n"
           "      --config <name>  Build this detector configuration.\n"
           "      --standalone     Build exactly one named subsystem on its own,\n"
           "                       in its local frame at the origin, with no\n"
           "                       world around it.\n"
           "      --list           Print the available subsystem names.\n"
           "      --list-configs   Print the available configurations, the\n"
           "                       default first.\n"
           "  -h, --help           Print this message.\n"
           "\n"
           "Every non-flag token names a subsystem. With none named, a complete\n"
           "detector is built: the default configuration, or the one given with\n"
           "--config. Named subsystems are placed in the world at their declared\n"
           "positions unless --standalone is given.\n";
}

/// @brief Print the name and description of every configuration.
void printConfigurations(std::ostream& out) {
    for (const auto& configuration : SHiP::geometry::kConfigurations) {
        out << configuration.name << "\t" << configuration.description << "\n";
    }
}

/// @brief The subsystems of a named configuration, or else @p names, comma
/// separated.
std::string contents(const std::string& configuration, const std::vector<std::string>& names) {
    std::string list;
    const auto append = [&list](std::string_view name) {
        if (!list.empty()) {
            list += ',';
        }
        list += name;
    };
    if (const auto* known = SHiP::geometry::findConfiguration(configuration)) {
        std::ranges::for_each(known->subsystems, append);
    } else {
        std::ranges::for_each(names, append);
    }
    return list;
}

/// @brief Create a directory of this process's own next to @p file, and so on
/// the same file system. @throws std::system_error if that fails.
std::filesystem::path makeDirectoryNextTo(const std::filesystem::path& file) {
    std::string path = file.string() + ".XXXXXX";
    if (mkdtemp(path.data()) == nullptr) {
        const int error = errno;
        throw std::system_error(error, std::generic_category(),
                                "Could not create a directory next to " + file.string());
    }
    return path;
}

/// @brief A private directory, removed at the end with what is left in it.
class PrivateDirectory {
   public:
    /// @param file The directory is created next to this file.
    explicit PrivateDirectory(const std::filesystem::path& file)
        : m_path(makeDirectoryNextTo(file)) {}
    ~PrivateDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }
    PrivateDirectory(const PrivateDirectory&) = delete;
    PrivateDirectory& operator=(const PrivateDirectory&) = delete;
    PrivateDirectory(PrivateDirectory&&) = delete;
    PrivateDirectory& operator=(PrivateDirectory&&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

   private:
    std::filesystem::path m_path;
};

/**
 * @brief Write a geometry, the volumes it publishes and its identity to
 * @p outputFile, replacing it.
 *
 * Both are written to a private file, which is then renamed. So a geometry is
 * never at the final path without its identity or with that of another build,
 * even if this one fails halfway or two of them write to the same path.
 *
 * @throws std::exception if a step fails; @p outputFile is then untouched.
 */
void writeDatabase(const GeoVPhysVol& geometry, const SHiP::geometry::Publishers& publishers,
                   const std::string& outputFile, const std::string& configuration,
                   const std::string& subsystems) {
    const PrivateDirectory directory{outputFile};
    const std::string file = (directory.path() / "geometry.db").string();
    {
        GMDBManager db(file);
        GeoModelIO::WriteGeoModel writer(db);
        geometry.exec(&writer);
        SHiP::geometry::savePublished(writer, publishers);
    }  // GeoModel closes the file here, before the identity is added to it.
    SHiP::geometry::identity::write(file, configuration, subsystems);
    std::filesystem::rename(file, outputFile);
}

}  // namespace

/**
 * @brief Entry point: parse the arguments, build, and serialise to SQLite.
 *
 * @param argc Argument count.
 * @param argv Flags (`--list`, `--list-configs`, `-o <file>`,
 *             `--config <name>`, `--standalone`, `--help`) and any number of
 *             subsystem names as spelled by `--list`.
 * @return 0 on success, 1 on a bad argument, an unknown subsystem or
 *         configuration, subsystems that exclude each other, a null geometry,
 *         or a failure to write the output file.
 */
int main(int argc, char* argv[]) {
    logToStderr();

    std::string outputFile;
    std::string configuration;       // given with --config
    std::vector<std::string> names;  // requested subsystem(s)
    bool standalone = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--list") {
            // Program output, not a log line: plain stdout so it stays pipeable.
            for (const auto& n : SHiP::geometry::subsystemNames()) {
                std::cout << n << "\n";
            }
            return 0;
        }
        if (arg == "--list-configs") {
            printConfigurations(std::cout);
            return 0;
        }
        if (arg == "-h" || arg == "--help") {
            printUsage(std::cout);
            return 0;
        }
        if (arg == "-o" || arg == "--output") {
            // A following option is not a file name: "-o --standalone X" must
            // not write a file called "--standalone".
            if (i + 1 >= argc || std::string_view(argv[i + 1]).starts_with('-')) {
                spdlog::error("{} needs a file name.", arg);
                printUsage(std::cerr);
                return 1;
            }
            outputFile = argv[++i];
        } else if (arg == "--config") {
            if (i + 1 >= argc || std::string_view(argv[i + 1]).starts_with('-')) {
                spdlog::error("--config needs a configuration name.");
                printUsage(std::cerr);
                return 1;
            }
            configuration = argv[++i];
            if (SHiP::geometry::findConfiguration(configuration) == nullptr) {
                spdlog::error("Unknown configuration: '{}'. Available configurations:",
                              configuration);
                printConfigurations(std::cerr);
                return 1;
            }
        } else if (arg == "--standalone") {
            standalone = true;
        } else if (arg.starts_with("-")) {
            spdlog::error("Unknown option: '{}'", arg);
            printUsage(std::cerr);
            return 1;
        } else {
            names.push_back(arg);
        }
    }

    // A subsystem is placed once however often it is named, so drop repeats
    // (keeping the first) rather than let them inflate the count that the
    // --standalone check and the output label rely on.
    std::vector<std::string> unique;
    for (const auto& name : names) {
        if (std::ranges::find(unique, name) != unique.end()) {
            spdlog::warn("'{}' named more than once; building it once.", name);
            continue;
        }
        unique.push_back(name);
    }
    names = std::move(unique);

    if (standalone && names.size() != 1) {
        spdlog::error("--standalone builds one subsystem, but {} were named.", names.size());
        printUsage(std::cerr);
        return 1;
    }

    if (!configuration.empty() && !names.empty()) {
        spdlog::error("--config builds a complete detector; name no subsystems with it.");
        printUsage(std::cerr);
        return 1;
    }
    if (configuration.empty() && names.empty()) {
        configuration = SHiP::geometry::kDefaultConfiguration.name;
    }

    // Owns the tree: it is freed when this goes out of scope.
    PVConstLink geometry;
    // Collects the volumes the factories publish while building (see
    // Publishing.h); they are written next to the tree.
    SHiP::geometry::Publishers publishers;
    std::string label;

    try {
        if (standalone) {
            // One subsystem by itself: no world, so it sits at the origin
            // rather than at its position in the detector.
            geometry = SHiP::geometry::buildSubsystem(names[0], publishers);
            label = names[0] + " (standalone)";
            if (outputFile.empty()) {
                outputFile = names[0] + ".db";
            }
        } else if (names.empty()) {
            // A complete detector.
            geometry = SHiP::geometry::assembleConfiguration(publishers, configuration);
            label = "full SHiP geometry (" + configuration + ")";
            if (outputFile.empty()) {
                outputFile = "ship_geometry.db";
            }
        } else {
            // A selection, assembled into the world at the placements the
            // subsystems declare (the world/cavern is always included).
            geometry = SHiP::geometry::assembleGeometry(publishers, names);
            label = names.size() == 1
                        ? names[0] + " (in the world)"
                        : "selection (" + std::to_string(names.size()) + " subsystems)";
            if (outputFile.empty()) {
                outputFile = "ship_selection.db";
            }
        }
    } catch (const SHiP::geometry::UnknownSubsystem& e) {
        // A mis-spelled name: offer the names that would have worked.
        spdlog::error("{}", e.what());
        // Older versions took the output file as a bare *.db argument.
        if (e.name().ends_with(".db")) {
            spdlog::info("Did you mean '-o {}'?", e.name());
        }
        spdlog::info("Available subsystems:");
        for (const auto& n : SHiP::geometry::subsystemNames()) {
            spdlog::info("  {}", n);
        }
        return 1;
    } catch (const std::exception& e) {
        spdlog::error("{}", e.what());
        return 1;
    }

    if (!geometry) {
        spdlog::error("Geometry is null (not yet implemented?).");
        return 1;
    }

    // Anything but a named configuration is "custom", or "standalone" if it is
    // in the subsystem's local frame rather than the world. The commit and that
    // name do not say what is in it, so it lists the subsystems.
    if (configuration.empty()) {
        configuration =
            standalone ? SHiP::geometry::identity::kStandalone : SHiP::geometry::identity::kCustom;
    }

    spdlog::info("Writing {} to {}", label, outputFile);
    try {
        writeDatabase(*geometry, publishers, outputFile, configuration,
                      contents(configuration, names));
    } catch (const std::exception& e) {
        spdlog::error("{}", e.what());
        return 1;
    }
    spdlog::info("Geometry identity: {}", SHiP::geometry::identity::shortId(configuration));
    spdlog::info("Done.");
    return 0;
}
