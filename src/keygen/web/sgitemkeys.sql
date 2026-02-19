CREATE TABLE `organisations` (
  `ID` int(11) NOT NULL,
  `Name` varchar(255) COLLATE utf8_unicode_ci NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

CREATE TABLE `ids` (
  `ID` int(11) NOT NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

CREATE TABLE `sgitemkeys` (
  `ID` int(11) NOT NULL COMMENT 'ID РєР»СЋС‡Р°',
  `OrgID` int(11) NOT NULL COMMENT 'ID РѕСЂРіР°РЅРёР·Р°С†РёРё',
  `hwid` text COLLATE utf8_unicode_ci NOT NULL COMMENT 'ID РјР°С€РёРЅС‹',
  `comment` text COLLATE utf8_unicode_ci COMMENT 'РљРѕРјРјРµРЅС‚Р°СЂРёР№',
  `expiration` date NOT NULL COMMENT 'Р”Р°С‚Р° РёСЃС‚РµС‡РµРЅРёСЏ РєР»СЋС‡Р°',
  `createdate` datetime NOT NULL COMMENT 'Р”Р°С‚Р° РіРµРЅРµСЂР°С†РёРё РєР»СЋС‡Р°',
  `expire` tinyint(1) NOT NULL,
  `sn` tinyint(1) NOT NULL COMMENT 'РЎРµСЂРёР№РЅС‹Р№ РЅРѕРјРµСЂ',
  `Thresholds` tinyint(1) NOT NULL COMMENT 'РџРѕСЂРѕРіРё',
  `lifecounter` tinyint(1) NOT NULL COMMENT 'Р’СЂРµРјСЏ Р¶РёР·РЅРё',
  `sensortype` tinyint(1) NOT NULL COMMENT 'РўРёРї СЃРµРЅСЃРѕСЂР°',
  `deviceclass` tinyint(1) NOT NULL COMMENT 'РљР»Р°СЃСЃ РїСЂРёР±РѕСЂР°',
  `sysinfo` tinyint(1) NOT NULL COMMENT 'РЎРёСЃС‚РµРјРЅС‹Рµ РЅР°СЃС‚СЂРѕР№РєРё',
  `tThresholds` tinyint(1) NOT NULL COMMENT 'РўРµРјРїРµСЂР°С‚СѓСЂРЅС‹Рµ РїРѕСЂРѕРіРё',
  `tcomp` tinyint(1) NOT NULL COMMENT 'РўРµРјРїРµСЂР°С‚СѓСЂРЅР°СЏ РєРѕРјРїРµРЅСЃР°С†РёСЏ',
  `calibration` tinyint(1) NOT NULL COMMENT 'РљР°Р»РёР±СЂРѕРІРєР°',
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
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT COMMENT 'ID РєР»СЋС‡Р°', AUTO_INCREMENT=1;

ALTER TABLE `tokens`
  MODIFY `ID` int(11) NOT NULL AUTO_INCREMENT, AUTO_INCREMENT=3;
COMMIT;

