// SPDX-License-Identifier: GPL-2.0-or-later
// Single-query, process-per-step persistence fixture. Link ONLY with libmariadbd.
#define EMBEDDED_LIBRARY
#include <mysql.h>
#include <iostream>
#include <string>
#include <iterator>

int main(int argc, char** argv)
{
    if (argc != 4) return 2;
    std::string base = std::string("--basedir=") + argv[1];
    std::string data = std::string("--datadir=") + argv[2];
    std::string temp = std::string("--tmpdir=") + argv[2];
    char app[]="coa_fixture", no[]="--no-defaults", local[]="--skip-networking";
    char small[]="--innodb-buffer-pool-size=32M", quiet[]="--log-warnings=0";
    char* options[] = {app,no,&base[0],&data[0],&temp[0],local,small,quiet,nullptr};
    if (mysql_server_init(8, options, nullptr)) return 3;
    MYSQL* db = mysql_init(nullptr);
    int rc = 0;
    if (!db || mysql_options(db,MYSQL_OPT_USE_EMBEDDED_CONNECTION,nullptr) ||
        !mysql_real_connect(db,nullptr,nullptr,nullptr,*argv[3]?argv[3]:nullptr,0,nullptr,0))
        rc=4;
    else
    {
        std::string sql((std::istreambuf_iterator<char>(std::cin)),std::istreambuf_iterator<char>());
        if (mysql_real_query(db,sql.c_str(),sql.size())) rc=5;
        else if (MYSQL_RES* r=mysql_store_result(db))
        {
            while (MYSQL_ROW row=mysql_fetch_row(r))
            {
                for (unsigned i=0; i<mysql_num_fields(r); ++i)
                    std::cout << (i ? "\t" : "") << (row[i] ? row[i] : "NULL");
                std::cout << '\n';
            }
            mysql_free_result(r);
        }
    }
    if (db)
    {
        if (rc) std::cerr << "SQL#" << mysql_errno(db) << ": " << mysql_error(db) << '\n';
        mysql_close(db);
    }
    mysql_server_end();
    return rc;
}
