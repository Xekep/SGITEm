CREATE TABLE `organisations` (
  `ID` int(11) NOT NULL,
  `Name` varchar(255) COLLATE utf8mb4_unicode_ci NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE `ids` (
  `ID` int(11) NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE `tokens` (
  `ID` int(11) NOT NULL,
  `Label` varchar(255) COLLATE utf8mb4_unicode_ci NOT NULL,
  `TokenHash` char(64) COLLATE utf8mb4_unicode_ci NOT NULL,
  `Scopes` varchar(128) COLLATE utf8mb4_unicode_ci NOT NULL,
  `Active` tinyint(1) NOT NULL DEFAULT 1,
  `Comment` text COLLATE utf8mb4_unicode_ci,
  `CreatedAt` datetime NOT NULL,
  `LastUsedAt` datetime DEFAULT NULL,
  `CreatedByTokenID` int(11) DEFAULT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE `sgitemkeys` (
  `ID` int(11) NOT NULL COMMENT 'ID ключа',
  `OrgID` int(11) NOT NULL COMMENT 'ID организации',
  `hwid` text COLLATE utf8mb4_unicode_ci NOT NULL COMMENT 'ID машины',
  `comment` text COLLATE utf8mb4_unicode_ci COMMENT 'Комментарий',
  `expiration` date NOT NULL COMMENT 'Дата истечения ключа',
  `createdate` datetime NOT NULL COMMENT 'Дата генерации ключа',
  `expire` tinyint(1) NOT NULL,
  `sn` tinyint(1) NOT NULL COMMENT 'Серийный номер',
  `Thresholds` tinyint(1) NOT NULL COMMENT 'Пороги',
  `lifecounter` tinyint(1) NOT NULL COMMENT 'Время жизни',
  `sensortype` tinyint(1) NOT NULL COMMENT 'Тип сенсора',
  `deviceclass` tinyint(1) NOT NULL COMMENT 'Класс прибора',
  `sysinfo` tinyint(1) NOT NULL COMMENT 'Системные настройки',
  `tThresholds` tinyint(1) NOT NULL COMMENT 'Температурные пороги',
  `tcomp` tinyint(1) NOT NULL COMMENT 'Температурная компенсация',
  `calibration` tinyint(1) NOT NULL COMMENT 'Градуировка',
  `hash` char(64) COLLATE utf8mb4_unicode_ci NOT NULL,
  `Revoked` tinyint(1) NOT NULL DEFAULT 0,
  `RevokedAt` datetime DEFAULT NULL,
  `RevokedReason` text COLLATE utf8mb4_unicode_ci,
  `CreatedByTokenID` int(11) DEFAULT NULL,
  `RevokedByTokenID` int(11) DEFAULT NULL,
  `ReissueSourceKeyID` int(11) DEFAULT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE `audit_log` (
  `ID` int(11) NOT NULL,
  `TokenID` int(11) DEFAULT NULL,
  `Action` varchar(64) COLLATE utf8mb4_unicode_ci NOT NULL,
  `EntityType` varchar(32) COLLATE utf8mb4_unicode_ci NOT NULL,
  `EntityID` int(11) DEFAULT NULL,
  `Details` text COLLATE utf8mb4_unicode_ci,
  `CreatedAt` datetime NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

ALTER TABLE `organisations`
  ADD PRIMARY KEY (`ID`),
  ADD UNIQUE KEY `Name` (`Name`);

ALTER TABLE `ids`
  ADD UNIQUE KEY `ID` (`ID`);

ALTER TABLE `tokens`
  ADD PRIMARY KEY (`ID`),
  ADD UNIQUE KEY `TokenHash` (`TokenHash`),
  ADD KEY `CreatedByTokenID` (`CreatedByTokenID`);

ALTER TABLE `sgitemkeys`
  ADD PRIMARY KEY (`ID`),
  ADD UNIQUE KEY `hash` (`hash`),
  ADD KEY `OrgID` (`OrgID`),
  ADD KEY `CreatedByTokenID` (`CreatedByTokenID`),
  ADD KEY `RevokedByTokenID` (`RevokedByTokenID`),
  ADD KEY `ReissueSourceKeyID` (`ReissueSourceKeyID`),
  ADD KEY `Revoked` (`Revoked`);

ALTER TABLE `audit_log`
  ADD PRIMARY KEY (`ID`),
  ADD KEY `TokenID` (`TokenID`),
  ADD KEY `EntityType` (`EntityType`),
  ADD KEY `EntityID` (`EntityID`),
  ADD KEY `CreatedAt` (`CreatedAt`);

ALTER TABLE `organisations`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT, AUTO_INCREMENT=1;

ALTER TABLE `tokens`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT, AUTO_INCREMENT=1;

ALTER TABLE `sgitemkeys`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT COMMENT 'ID ключа', AUTO_INCREMENT=1;

ALTER TABLE `audit_log`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT, AUTO_INCREMENT=1;

ALTER TABLE `tokens`
  ADD CONSTRAINT `tokens_created_by_fk`
    FOREIGN KEY (`CreatedByTokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL;

ALTER TABLE `sgitemkeys`
  ADD CONSTRAINT `sgitemkeys_created_by_fk`
    FOREIGN KEY (`CreatedByTokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL,
  ADD CONSTRAINT `sgitemkeys_revoked_by_fk`
    FOREIGN KEY (`RevokedByTokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL,
  ADD CONSTRAINT `sgitemkeys_reissue_source_fk`
    FOREIGN KEY (`ReissueSourceKeyID`) REFERENCES `sgitemkeys` (`ID`) ON DELETE SET NULL,
  ADD CONSTRAINT `sgitemkeys_org_fk`
    FOREIGN KEY (`OrgID`) REFERENCES `organisations` (`ID`) ON DELETE CASCADE;

ALTER TABLE `audit_log`
  ADD CONSTRAINT `audit_log_token_fk`
    FOREIGN KEY (`TokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL;

COMMIT;
