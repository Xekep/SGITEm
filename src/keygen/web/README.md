# SGITEm KeyGen API

Эта папка содержит PHP API для генератора ключей `KeyGen`. Актуальный сценарий развёртывания — `nginx + php-fpm + MySQL/MariaDB`.

## Что здесь лежит

- `index.php` — точка входа API.
- `class.database.php`, `class.mysqlidb.php` — работа с БД и бизнес-операции.
- `class.keycodec.php` — серверный выпуск, проверка и разбор ключей.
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
3. По умолчанию API читает ключи из `../keys/activation_public.key` и `../keys/activation_private.key`.
4. Если нужно переопределить их явно, задай `key_public` и `key_private` в `config.local.php`.
5. Создай пустую базу и загрузи схему:

```bash
mysql -u sgitemkeys -p sgitemkeys < sgitemkeys.sql
```

6. Разверни папку `web/` за `nginx` и `php-fpm`.
7. Создай первый `admin`-токен:

```bash
php create_admin_token.php "Admin workstation" "Bootstrap token"
```

8. Используй выданный токен в продовом `KeyGen`.
9. Если это `admin`-токен, дальнейший выпуск и отключение рабочих токенов можно делать прямо из окна `Токены API...` в `KeyGen`.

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
4. Если доступен приватный ключ, проверь `POST /api/buildkey`.
5. Если доступен публичный ключ, проверь `POST /api/checkkey`.
6. После изменения организаций, ключей или токенов проверь записи в `audit_log`.

## Права токенов

- `read` — `ping`, `orgslist`, `keyslist`, `checkkey`
- `issue` — `buildkey`, `addorg`, `addkey`, `reissuekey`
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
- Для `POST /api/buildkey` серверу нужен `key_private`.
- Для `POST /api/checkkey` серверу нужен `key_public`.
- Если `key_public` и `key_private` не заданы явно, API пытается читать их из `src/keygen/keys`.
- Для `nginx` файл `htaccess` не нужен.
- Токены в БД хранятся только в виде `SHA-256` хеша, не в открытом виде.
