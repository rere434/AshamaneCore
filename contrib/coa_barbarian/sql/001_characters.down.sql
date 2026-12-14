-- SPDX-License-Identifier: GPL-2.0-or-later
-- Offline rollback only. Disable the module first and make a database backup.
-- A previous backup name collision aborts the rename instead of losing data.
RENAME TABLE coa_legion_barbarian TO coa_legion_barbarian_v1_backup;
