-- SPDX-License-Identifier: GPL-2.0-or-later
-- Apply manually to the CHARACTERS schema, before enabling Coa.Barbarian.Enable.
-- There is no player-class change, automatic conversion, or initial INSERT.
CREATE TABLE IF NOT EXISTS coa_legion_barbarian (
  guid BIGINT UNSIGNED NOT NULL,
  account_id INT UNSIGNED NOT NULL,
  identity_code VARCHAR(16) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT 'barbarian',
  schema_version INT UNSIGNED NOT NULL DEFAULT 1,
  spec_id INT UNSIGNED NOT NULL,
  brutality_talent INT UNSIGNED NOT NULL DEFAULT 0,
  ancestry_talent INT UNSIGNED NOT NULL DEFAULT 0,
  energy INT UNSIGNED NOT NULL DEFAULT 100,
  energy_ms INT UNSIGNED NOT NULL DEFAULT 0,
  cups INT UNSIGNED NOT NULL DEFAULT 0,
  cup_ms INT UNSIGNED NOT NULL DEFAULT 0,
  horn_ready_ms BIGINT UNSIGNED NOT NULL DEFAULT 0,
  gcd_ready_ms BIGINT UNSIGNED NOT NULL DEFAULT 0,
  revision BIGINT UNSIGNED NOT NULL DEFAULT 1,
  PRIMARY KEY (guid),
  CONSTRAINT coa_barbarian_spec CHECK (spec_id IN (0,31,33)),
  CONSTRAINT coa_barbarian_owner CHECK (guid>0 AND account_id>0),
  CONSTRAINT coa_barbarian_kind CHECK (identity_code='barbarian' AND schema_version=1),
  CONSTRAINT coa_barbarian_fury CHECK (brutality_talent IN (0,300505,705222)),
  CONSTRAINT coa_barbarian_elder CHECK (ancestry_talent IN (0,92083)),
  CONSTRAINT coa_barbarian_energy CHECK (energy<=100 AND energy_ms<100 AND (energy<100 OR energy_ms=0)),
  CONSTRAINT coa_barbarian_fill CHECK (cups<=5 AND cup_ms<2000 AND (cups<5 OR cup_ms=0)
      AND ((spec_id=33 AND ancestry_talent=92083) OR (cups=0 AND cup_ms=0))),
  CONSTRAINT coa_barbarian_valid CHECK (revision>0 AND horn_ready_ms<=253402300799999 AND gcd_ready_ms<=253402300799999)
) ENGINE=InnoDB;
