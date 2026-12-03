#include "BackupPathUtils.hxx"

#include <cctype>
#include <sstream>
#include <string>

namespace BackupPathUtils {

    const std::string backup_root = "D:/DatabaseBackups";

    bool valid_identifier(const std::string& value) {

        if (value.empty()) {
            return false;
        }

        for (unsigned char character : value) {

            if (!std::isalnum(character) && character != '_') {

                return false;
            }
        }

        return true;
    }

    bool valid_database_name(const std::string& name) {

        return valid_identifier(name);
    }

    bool valid_backup_filename(const std::string& file_name) {

        if (file_name.empty() ||
            file_name[0] == '/' ||
            file_name.find('\\') != std::string::npos ||
            file_name[file_name.size() - 1] == '/') {

                return false;
            }

        const std::size_t slash = file_name.find_last_of('/');
        const std::size_t base_name_start = slash == std::string::npos ? 0 : slash + 1;

        const std::string extensions[] = {
            ".dump",
            ".sql.gz",
            ".archive.gz"
        };

        bool has_valid_extension = false;

        for (const std::string& extension : extensions) {

            if (file_name.size() - base_name_start > extension.size() &&
                file_name.compare(
                    file_name.size() - extension.size(),
                    extension.size(),
                    extension) == 0) {

                has_valid_extension = true;
                break;
            }
        }

        if (!has_valid_extension) {

            return false;
        }

        std::string component;

        for (unsigned char character : file_name) {

            if (character == '/') {

                if (component.empty() ||
                    component == "." ||
                    component == "..") {

                    return false;
                }

                component.clear();
                continue;
            }

            if (!std::isalnum(character) &&
                character != '_' &&
                character != '-' &&
                character != '.') {

                return false;
            }

            component += static_cast<char>(character);

        }

        return !component.empty() &&
                component != "." &&
                component != "..";
        
    }

    bool make_backup_directory_paths(
        const std::string& destination,
        std::string& host_directory,
        std::string& container_directory) {

        host_directory = destination;

        for (char& character : host_directory) {

            if (character == '\\') {
                character = '/';
            }
        }

        const std::string root_prefix = backup_root + "/";

        if (host_directory != backup_root &&
            host_directory.compare(
                0,
                root_prefix.size(),
                root_prefix) != 0) {

            return false;
        }

        const std::string relative = host_directory.substr(backup_root.size());

        std::istringstream parts(relative);
        std::string part;

        while (std::getline(parts, part, '/')) {

            if (part == "." || part == "..") {

                return false;
            }

            for (unsigned char character : part) {

                if (!std::isalnum(character) &&
                    character != '_' &&
                    character != '-') {

                    return false;
                }
            }
        }

        container_directory = "/backups" + relative;
        return true;

    }
}