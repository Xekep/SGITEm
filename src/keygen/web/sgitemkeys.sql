CREATE TABLE `organisations` (
  `ID` int(11) NOT NULL,
  `Name` varchar(255) COLLATE utf8_unicode_ci NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

CREATE TABLE `ids` (
  `ID` int(11) NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

CREATE TABLE `sgitemkeys` (
  `ID` int(11) NOT NULL COMMENT 'ID ключа',
  `OrgID` int(11) NOT NULL COMMENT 'ID организации',
  `hwid` text COLLATE utf8_unicode_ci NOT NULL COMMENT 'ID машины',
  `comment` text COLLATE utf8_unicode_ci COMMENT 'Комментарий',
  `expiration` date NOT NULL COMMENT 'Дата истечения ключа',
  `createdate` datetime NOT NULL COMMENT 'Дата генерации ключа',
  `expire` tinyint(1) NOT NULL,
  `sn` tinyint(1) NOT NULL COMMENT 'Серийный номер',
  `thresolds` tinyint(1) NOT NULL COMMENT 'Пороги',
  `lifecounter` tinyint(1) NOT NULL COMMENT 'Время жизни',
  `sensortype` tinyint(1) NOT NULL COMMENT 'Тип сенсора',
  `deviceclass` tinyint(1) NOT NULL COMMENT 'Класс прибора',
  `sysinfo` tinyint(1) NOT NULL COMMENT 'Системные настройки',
  `tthresolds` tinyint(1) NOT NULL COMMENT 'Температурные пороги',
  `tcomp` tinyint(1) NOT NULL COMMENT 'Температурная компенсация',
  `calibration` tinyint(1) NOT NULL COMMENT 'Калибровка',
  `hash` text COLLATE utf8_unicode_ci NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

CREATE TABLE `tokens` (
  `ID` int(11) NOT NULL,
  `Token` text COLLATE utf8_unicode_ci NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

INSERT INTO `tokens` (`ID`, `Token`) VALUES
(1, 'lolkek');

ALTER TABLE `organisations`
  ADD PRIMARY KEY (`ID`),
  ADD UNIQUE KEY `Name` (`Name`);

ALTER TABLE `sgitemkeys`
  ADD PRIMARY KEY (`ID`),
  ADD UNIQUE KEY `ID` (`ID`),
  ADD UNIQUE KEY `hash` (`hash`(32));

ALTER TABLE `tokens`
  ADD PRIMARY KEY (`ID`);
  
ALTER TABLE `ids`
  ADD UNIQUE KEY `ID` (`ID`);

ALTER TABLE `organisations`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT, AUTO_INCREMENT=1;

ALTER TABLE `sgitemkeys`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT COMMENT 'ID ключа', AUTO_INCREMENT=1;

ALTER TABLE `tokens`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT, AUTO_INCREMENT=3;
COMMIT;
