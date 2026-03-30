# SGITEm KeyGen API

Эта папка содержит простой PHP API для генератора ключей. Ниже оставлен один актуальный сценарий развёртывания: `nginx + php-fpm + MySQL/MariaDB`.

## Что здесь лежит

- `index.php` — точка входа API.
- `class.database.php`, `class.mysqlidb.php` — работа с БД.
- `class.keycodec.php` — серверная проверка и разбор ключей.
- `config.local.example.php` — пример локальной конфигурации.
- `create_admin_token.php` — создание первого admin-токена из CLI.
- `sgitemkeys.sql` — полная схема БД.
- `BACKUP_RESTORE.md` — заметки по резервному копированию.
- `htaccess` — legacy-файл для Apache, под `nginx` не нужен.

## Быстрый старт

1. Скопируй `config.local.example.php` в `config.local.php`.
2. Заполни параметры подключения к БД.
3. Если в API-режиме нужна проверка ключей, задай `key_public` в `config.local.php`.
4. Создай пустую базу и загрузи схему:

```bash
mysql -u sgitemkeys -p sgitemkeys < sgitemkeys.sql
```

5. Разверни папку `web/` за `nginx` и `php-fpm`.
6. Создай первый admin-токен:

```bash
php create_admin_token.php "Admin workstation" "Bootstrap token"
```

7. Используй выданный токен в настройках генератора ключей.
8. Если это `admin`-токен, дальнейший выпуск и отключение рабочих токенов можно делать прямо из окна `Токены API...` в `KeyGen`.

## Пример конфигурации nginx

Ниже минимальная конфигурация для отдельного виртуального хоста:

```nginx
server {
    listen 80;
    server_name api.example.local;
    return 301 https://$host$request_uri;
}

server {
    listen 443 ssl http2;
    server_name api.example.local;

    ssl_certificate     /etc/ssl/certs/sgitem-api.crt;
    ssl_certificate_key /etc/ssl/private/sgitem-api.key;

    root /var/www/sgitem-keygen;
    index index.php;

    location /api/ {
        rewrite ^/api/(.*)$ /index.php?p=$1 last;
    }

    location ~ \.php$ {
        include snippets/fastcgi-php.conf;
        fastcgi_pass unix:/run/php/php8.2-fpm.sock;
    }
}
```

Если `php-fpm` слушает TCP, замени `fastcgi_pass` на адрес вида `127.0.0.1:9000`.

## Проверка после развёртывания

1. Убедись, что `config.local.php` читается и подключение к БД работает.
2. Выполни `php create_admin_token.php`, сохрани выданный токен.
3. Проверь `GET /api/ping` с этим токеном.
4. Если задан `key_public`, проверь `POST /api/checkkey` на любом тестовом ключе.
5. После первого изменения организации или ключа проверь, что в `audit_log` появились записи.

## Права токенов

- `read` — `ping`, `orgslist`, `keyslist`, `checkkey`
- `issue` — `addorg`, `addkey`, `reissuekey`
- `delete` — `delorg`, `revokekey`, `restorekey`, `delkey`
- `admin` — все права и выпуск новых токенов

## Управление токенами

После bootstrap через `create_admin_token.php` дальнейшая работа обычно выглядит так:

1. входишь в `KeyGen` с `admin`-токеном;
2. открываешь окно `Токены API...`;
3. выпускаешь отдельные токены для ролей `read`, `issue`, `delete`;
4. при необходимости отключаешь токены без удаления истории.

Plain token показывается только в момент создания. В БД хранится только его `SHA-256` хеш.

## Важные замечания

- В БД хранятся только `SHA-256` хеши токенов, не исходные значения.
- Для `POST /api/checkkey` серверу нужен `key_public` в `config.local.php` или в `SGITEM_KEYGEN_PUBLIC_KEY`.
- API отклоняет обычный HTTP, если запрос не с `localhost` и в конфиге не разрешён insecure localhost.
- Для `nginx` файл `htaccess` не используется.
