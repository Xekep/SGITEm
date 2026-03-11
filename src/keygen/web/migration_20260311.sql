ALTER TABLE `tokens`
  DROP INDEX `Token`,
  ADD COLUMN `Label` varchar(255) COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Token' AFTER `ID`,
  ADD COLUMN `TokenHash` char(64) COLLATE utf8mb4_unicode_ci NULL AFTER `Label`,
  ADD COLUMN `Scopes` varchar(128) COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'read' AFTER `TokenHash`,
  ADD COLUMN `Active` tinyint(1) NOT NULL DEFAULT 1 AFTER `Scopes`,
  ADD COLUMN `Comment` text COLLATE utf8mb4_unicode_ci NULL AFTER `Active`,
  ADD COLUMN `CreatedAt` datetime NOT NULL DEFAULT CURRENT_TIMESTAMP AFTER `Comment`,
  ADD COLUMN `LastUsedAt` datetime NULL AFTER `CreatedAt`,
  ADD COLUMN `CreatedByTokenID` int(11) NULL AFTER `LastUsedAt`;

UPDATE `tokens` SET `TokenHash` = SHA2(`Token`, 256) WHERE `TokenHash` IS NULL;
ALTER TABLE `tokens`
  DROP COLUMN `Token`,
  MODIFY `TokenHash` char(64) COLLATE utf8mb4_unicode_ci NOT NULL,
  ADD UNIQUE KEY `TokenHash` (`TokenHash`),
  ADD KEY `CreatedByTokenID` (`CreatedByTokenID`);

ALTER TABLE `sgitemkeys`
  MODIFY `hash` char(64) COLLATE utf8mb4_unicode_ci NOT NULL,
  ADD COLUMN `Revoked` tinyint(1) NOT NULL DEFAULT 0 AFTER `hash`,
  ADD COLUMN `RevokedAt` datetime NULL AFTER `Revoked`,
  ADD COLUMN `RevokedReason` text COLLATE utf8mb4_unicode_ci NULL AFTER `RevokedAt`,
  ADD COLUMN `CreatedByTokenID` int(11) NULL AFTER `RevokedReason`,
  ADD COLUMN `RevokedByTokenID` int(11) NULL AFTER `CreatedByTokenID`,
  ADD COLUMN `ReissueSourceKeyID` int(11) NULL AFTER `RevokedByTokenID`,
  ADD KEY `CreatedByTokenID` (`CreatedByTokenID`),
  ADD KEY `RevokedByTokenID` (`RevokedByTokenID`),
  ADD KEY `ReissueSourceKeyID` (`ReissueSourceKeyID`),
  ADD KEY `Revoked` (`Revoked`);

CREATE TABLE IF NOT EXISTS `audit_log` (
  `ID` int(11) NOT NULL AUTO_INCREMENT,
  `TokenID` int(11) DEFAULT NULL,
  `Action` varchar(64) COLLATE utf8mb4_unicode_ci NOT NULL,
  `EntityType` varchar(32) COLLATE utf8mb4_unicode_ci NOT NULL,
  `EntityID` int(11) DEFAULT NULL,
  `Details` text COLLATE utf8mb4_unicode_ci,
  `CreatedAt` datetime NOT NULL,
  PRIMARY KEY (`ID`),
  KEY `TokenID` (`TokenID`),
  KEY `EntityType` (`EntityType`),
  KEY `EntityID` (`EntityID`),
  KEY `CreatedAt` (`CreatedAt`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

ALTER TABLE `tokens`
  ADD CONSTRAINT `tokens_created_by_fk`
    FOREIGN KEY (`CreatedByTokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL;

ALTER TABLE `sgitemkeys`
  ADD CONSTRAINT `sgitemkeys_created_by_fk`
    FOREIGN KEY (`CreatedByTokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL,
  ADD CONSTRAINT `sgitemkeys_revoked_by_fk`
    FOREIGN KEY (`RevokedByTokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL,
  ADD CONSTRAINT `sgitemkeys_reissue_source_fk`
    FOREIGN KEY (`ReissueSourceKeyID`) REFERENCES `sgitemkeys` (`ID`) ON DELETE SET NULL;

ALTER TABLE `audit_log`
  ADD CONSTRAINT `audit_log_token_fk`
    FOREIGN KEY (`TokenID`) REFERENCES `tokens` (`ID`) ON DELETE SET NULL;
