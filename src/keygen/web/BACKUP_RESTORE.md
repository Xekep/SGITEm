# Backup / Restore

## Backup

```bash
mysqldump --single-transaction --routines --triggers sgitemkeys > sgitemkeys_backup.sql
```

Also save:
- `config.local.php`
- TLS certificate/key used by the web server

## Restore

```bash
mysql sgitemkeys < sgitemkeys_backup.sql
```

Then restore:
- `config.local.php`
- TLS certificate/key

## Operational checks after restore
1. `php create_admin_token.php` is **not** required if the `tokens` table was restored.
2. Verify `GET /api/ping` with a known token.
3. Verify that `audit_log` still receives new entries.
