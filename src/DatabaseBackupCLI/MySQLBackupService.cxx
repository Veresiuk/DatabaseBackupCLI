#include "BackupService.hxx"

#include <cstdlib>
#include <string>

int create_mysql_backup(
    const std::string& database_name,
    const std::string& container_path
) {

    const std::string command = 
        "docker compose exec -T mysql "
        "sh /scripts/mysql_backup.sh " +
        database_name + " " + container_path;

    return std::system(command.c_str()) == 0 ? 0 : 1;
}

int restore_mysql_backup(
    const std::string& target_database,
    const std::string& container_path
) {

    const std::string command =
        "docker compose exec -T mysql "
        "sh /scripts/mysql_restore.sh " +
        target_database + " " + container_path;

    return std::system(command.c_str()) == 0 ? 0 : 1;
}