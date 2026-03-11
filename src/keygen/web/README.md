# SGITEm KeyGen API

## Deploy
1. Copy `config.local.example.php` to `config.local.php`.
2. Fill DB connection parameters.
3. Apply `sgitemkeys.sql` for a new DB or `migration_20260311.sql` for an existing one.
4. Publish the `web/` folder behind HTTPS.
5. Create the first admin token:

```bash
php create_admin_token.php "Admin workstation" "Bootstrap token"
```

6. Put the issued token into the generator settings and create role-specific tokens through `POST /api/addtoken`.

## Token scopes
- `read`: `ping`, `orgslist`, `keyslist`
- `issue`: `addorg`, `addkey`, `reissuekey`
- `delete`: `delorg`, `revokekey`, `restorekey`, `delkey`
- `admin`: all scopes and token issuance

## Notes
- Raw tokens are not stored in DB, only `SHA-256` hashes.
- API rejects plain HTTP unless request comes from localhost and `allow_insecure_localhost=true`.
- All key and org mutations are written to `audit_log`.
