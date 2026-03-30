# SGITEm KeyGen API

Эта папка содержит PHP API для генератора ключей `KeyGen`. Актуальный сценарий развёртывания — `nginx + php-fpm + MySQL/MariaDB`.

## Что здесь лежит

- `index.php` — точка входа API.
- `class.database.php`, `class.mysqlidb.php` — работа с БД и бизнес-операции.
- `class.keycodec.php` — серверная проверка и разбор ключей.
- `config.local.example.php` — пример локальной конфигурации.
- `create_admin_token.php` — выпуск первого `admin`-токена из CLI.
- `sgitemkeys.sql` — актуальная схема БД.
- `BACKUP_RESTORE.md` — заметки по резервному копированию.
- `htaccess` — legacy-файл для Apache; при `nginx` не используется.

## Важное изменение схемы

Текущая версия API и `KeyGen` использует единое поле `CapabilitiesMask` и новый формат ключа с полем `caps`.

Это значит:

- старая схема БД больше не поддерживается;
- старые ключи и старая таблица `sgitemkeys` несовместимы;
- для новой установки нужно применять именно текущий `sgitemkeys.sql`.

Если у тебя уже была старая база, безопасный путь сейчас один: создать новую схему заново и импортировать актуальный `sgitemkeys.sql`.

## Быстрый старт

1. Скопируй `config.local.example.php` в `config.local.php`.
2. Заполни параметры подключения к БД.
3. Если нужна серверная проверка ключей, задай `key_public` в `config.local.php`.
4. Создай пустую базу и загрузи схему:

```bash
mysql -u sgitemkeys -p sgitemkeys < sgitemkeys.sql
```

5. Разверни папку `web/` за `nginx` и `php-fpm`.
6. Создай первый `admin`-токен:

```bash
php create_admin_token.php "Admin workstation" "Bootstrap token"
```

7. Используй выданный токен в настройках `KeyGen`.
8. Если это `admin`-токен, дальнейший выпуск и отключение рабочих токенов можно делать прямо из окна `Токены API...` в `KeyGen`.

## Пример конфигурации nginx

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
2. Выполни `php create_admin_token.php` и сохрани выданный токен.
3. Проверь `GET /api/ping` с этим токеном.
4. Если задан `key_public`, проверь `POST /api/checkkey` на тестовом ключе.
5. После изменения организаций, ключей или токенов проверь записи в `audit_log`.

## Права токенов

- `read` — `ping`, `orgslist`, `keyslist`, `checkkey`
- `issue` — `addorg`, `addkey`, `reissuekey`
- `delete` — `delorg`, `revokekey`, `restorekey`, `delkey`
- `admin` — все права и выпуск новых токенов

## Управление токенами

Обычный поток работы после bootstrap выглядит так:

1. входишь в `KeyGen` с `admin`-токеном;
2. открываешь окно `Токены API...`;
3. выпускаешь отдельные токены под роли `read`, `issue`, `delete`;
4. при необходимости отключаешь токены без потери истории.

Plain token показывается только в момент создания. В БД хранится только его `SHA-256` хеш.

## Замечания по безопасности

- API отклоняет обычный HTTP, если запрос не с `localhost` и в конфиге не разрешён insecure localhost.
- Для `POST /api/checkkey` серверу нужен `key_public` в `config.local.php` или в `SGITEM_KEYGEN_PUBLIC_KEY`.
- Для `nginx` файл `htaccess` не нужен.
- Токены в БД хранятся только в виде `SHA-256` хеша, не в открытом виде.
