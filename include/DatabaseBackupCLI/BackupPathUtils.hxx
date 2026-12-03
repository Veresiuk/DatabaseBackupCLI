#ifndef BACKUP_PATH_UTTLS_HXX
#define BACKUP_PATH_UTTLS_HXX

#include <string>

namespace BackupPathUtils {

    extern const std::string backup_root;

    bool valid_identifier(const std::string& value);
    bool valid_backup_filename(const std::string& file_name);
    bool valid_database_name(const std::string& name);

    bool make_backup_directory_paths(
        const std::string& destination,
        std::string& host_directory,
        std::string& container_directory);
}


#endif