<?php
declare(strict_types=1);

require_once 'class.mysqlidb.php';

class database
{
    private const MAX_CAPABILITIES_MASK = 0x1FF;

    private MysqliDb $db;
    private array $config;
    private array $tokenLabelCache = [];

    public function __construct()
    {
        $this->config = $this->loadConfig();
        $host = $this->config['db_host'] ?? 'localhost';
        $user = $this->config['db_user'] ?? '';
        $password = $this->config['db_password'] ?? '';
        $name = $this->config['db_name'] ?? 'sgitemkeys';

        if ($user === '' || $password === '') {
            throw new RuntimeException('Не заданы параметры подключения к базе данных keygen');
        }

        $this->db = new MysqliDb($host, $user, $password, $name);
    }

    public function requireHttps(): bool
    {
        return (bool) ($this->config['require_https'] ?? true);
    }

    public function allowInsecureLocalhost(): bool
    {
        return (bool) ($this->config['allow_insecure_localhost'] ?? true);
    }

    public function publicKey(): string
    {
        return trim((string) ($this->config['key_public'] ?? ''));
    }

    public function privateKey(): string
    {
        return trim((string) ($this->config['key_private'] ?? ''));
    }

    public function hasPublicKey(): bool
    {
        return $this->publicKey() !== '';
    }

    public function hasPrivateKey(): bool
    {
        return $this->privateKey() !== '';
    }

    public function findToken(string $token): ?array
    {
        $token = trim($token);
        if ($token === '') {
            return null;
        }

        $tokenHash = hash('sha256', $token);
        $row = $this->db
            ->where('TokenHash', $tokenHash)
            ->where('Active', 1)
            ->getOne('tokens');
        if (!is_array($row)) {
            return null;
        }

        $this->db->where('ID', (int) $row['ID'])->update('tokens', ['LastUsedAt' => $this->db->now()]);
        $this->tokenLabelCache[(int) $row['ID']] = (string) $row['Label'];
        return $row;
    }

    public function tokenHasScope(array $token, string $scope): bool
    {
        $scopes = $this->normalizeScopes(explode(',', (string) ($token['Scopes'] ?? '')));
        return in_array('admin', $scopes, true) || in_array($scope, $scopes, true);
    }

    public function scopesText(array $token): string
    {
        return implode(', ', $this->normalizeScopes(explode(',', (string) ($token['Scopes'] ?? ''))));
    }

    public function createToken(string $label, array $scopes, string $comment, ?int $createdByTokenId): array
    {
        $label = trim($label);
        if ($label === '') {
            throw new RuntimeException('Метка токена не может быть пустой');
        }

        $normalizedScopes = $this->normalizeScopes($scopes);
        if ($normalizedScopes === []) {
            throw new RuntimeException('У токена должна быть хотя бы одна роль');
        }

        $plainToken = rtrim(strtr(base64_encode(random_bytes(24)), '+/', '-_'), '=');
        $payload = [
            'Label' => $label,
            'TokenHash' => hash('sha256', $plainToken),
            'Scopes' => implode(',', $normalizedScopes),
            'Active' => 1,
            'Comment' => trim($comment),
            'CreatedAt' => $this->db->now(),
            'CreatedByTokenID' => $createdByTokenId,
        ];
        $tokenId = $this->db->insert('tokens', $payload);
        if (!$tokenId) {
            throw new RuntimeException('Не удалось создать токен');
        }

        $this->audit($createdByTokenId, 'token.create', 'token', (int) $tokenId, [
            'label' => $label,
            'scopes' => $normalizedScopes,
        ]);

        return [
            'ID' => (int) $tokenId,
            'Label' => $label,
            'Scopes' => implode(',', $normalizedScopes),
            'Token' => $plainToken,
        ];
    }

    public function gettokens(): array
    {
        $rows = $this->db->orderBy('Active', 'DESC')
            ->orderBy('ID', 'DESC')
            ->get('tokens');
        foreach ($rows as &$row) {
            $row['CreatedBy'] = $this->tokenLabelById((int) ($row['CreatedByTokenID'] ?? 0));
        }
        unset($row);
        return $rows;
    }

    public function settokenactive(int $tokenId, bool $active, int $actorTokenId): bool
    {
        if ($tokenId <= 0) {
            throw new RuntimeException('Некорректный идентификатор токена');
        }

        $token = $this->db->where('ID', $tokenId)->getOne('tokens');
        if (!is_array($token)) {
            throw new RuntimeException('Токен не найден');
        }

        if (!$active && $tokenId === $actorTokenId) {
            throw new RuntimeException('Нельзя отключить текущий токен');
        }

        if ((int) ($token['Active'] ?? 0) === ($active ? 1 : 0)) {
            return true;
        }

        $updated = $this->db->where('ID', $tokenId)->update('tokens', [
            'Active' => $active ? 1 : 0,
        ]);
        if (!$updated) {
            throw new RuntimeException($active
                ? 'Не удалось включить токен'
                : 'Не удалось отключить токен');
        }

        $this->audit($actorTokenId, $active ? 'token.activate' : 'token.deactivate', 'token', $tokenId, [
            'label' => (string) ($token['Label'] ?? ''),
        ]);
        return true;
    }

    public function addkey(array $keydata, int $tokenId, ?int $sourceKeyId = null): int
    {
        $orgId = (int) $keydata['OrgID'];
        $this->ensureOrganisationExists($orgId);
        $capabilitiesMask = $this->normalizeCapabilitiesMask($keydata['CapabilitiesMask'] ?? null);

        $expiration = '0000-00-00';
        if (!empty($keydata['expire'])) {
            $date = DateTime::createFromFormat('d-m-Y', (string) $keydata['expiration']);
            if ($date === false) {
                throw new RuntimeException('Некорректная дата истечения ключа');
            }
            $expiration = $date->format('Y-m-d');
        }

        $data = [
            'OrgID' => $orgId,
            'hwid' => trim((string) $keydata['hwid']),
            'expiration' => $expiration,
            'createdate' => $this->db->now(),
            'expire' => (int) !empty($keydata['expire']),
            'CapabilitiesMask' => $capabilitiesMask,
            'comment' => trim((string) ($keydata['comment'] ?? '')),
            'Revoked' => 0,
            'RevokedAt' => null,
            'RevokedReason' => null,
            'CreatedByTokenID' => $tokenId,
            'RevokedByTokenID' => null,
            'ReissueSourceKeyID' => $sourceKeyId,
        ];
        if ($data['hwid'] === '') {
            throw new RuntimeException('HWID не может быть пустым');
        }
        $data['hash'] = hash('sha256', json_encode($data, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES));

        $insertId = $this->db->insert('sgitemkeys', $data);
        if (!$insertId) {
            throw new RuntimeException('Не удалось добавить ключ');
        }

        $this->audit($tokenId, 'key.issue', 'key', (int) $insertId, [
            'orgId' => $orgId,
            'hwid' => $data['hwid'],
            'sourceKeyId' => $sourceKeyId,
            'capabilitiesMask' => $capabilitiesMask,
        ]);
        return (int) $insertId;
    }

    public function getkeys(int $orgid): array
    {
        $rows = $this->db->where('OrgID', $orgid)->orderBy('ID', 'ASC')->get('sgitemkeys');
        foreach ($rows as &$row) {
            $row['CreatedBy'] = $this->tokenLabelById((int) ($row['CreatedByTokenID'] ?? 0));
            $row['RevokedBy'] = $this->tokenLabelById((int) ($row['RevokedByTokenID'] ?? 0));
        }
        unset($row);
        return $rows;
    }

    public function getkey(int $keyid): array
    {
        $row = $this->db->where('ID', $keyid)->getOne('sgitemkeys');
        if (!is_array($row)) {
            throw new RuntimeException('Ключ не найден');
        }
        return $row;
    }

    public function revokekey(int $keyid, string $reason, int $tokenId): bool
    {
        $row = $this->getkey($keyid);
        if ((int) ($row['Revoked'] ?? 0) === 1) {
            throw new RuntimeException('Ключ уже отозван');
        }

        $reason = trim($reason);
        if ($reason === '') {
            throw new RuntimeException('Причина отзыва не может быть пустой');
        }

        $updated = $this->db
            ->where('ID', $keyid)
            ->update('sgitemkeys', [
                'Revoked' => 1,
                'RevokedAt' => $this->db->now(),
                'RevokedReason' => $reason,
                'RevokedByTokenID' => $tokenId,
            ]);
        if (!$updated) {
            throw new RuntimeException('Не удалось отозвать ключ');
        }

        $this->audit($tokenId, 'key.revoke', 'key', $keyid, ['reason' => $reason]);
        return true;
    }

    public function restorekey(int $keyid, int $tokenId): bool
    {
        $row = $this->getkey($keyid);
        if ((int) ($row['Revoked'] ?? 0) !== 1) {
            throw new RuntimeException('Ключ не находится в состоянии отзыва');
        }

        $updated = $this->db
            ->where('ID', $keyid)
            ->update('sgitemkeys', [
                'Revoked' => 0,
                'RevokedAt' => null,
                'RevokedReason' => null,
                'RevokedByTokenID' => null,
            ]);
        if (!$updated) {
            throw new RuntimeException('Не удалось восстановить ключ');
        }

        $this->audit($tokenId, 'key.restore', 'key', $keyid, []);
        return true;
    }

    public function reissuekey(int $keyid, string $comment, int $tokenId): int
    {
        $row = $this->getkey($keyid);
        return $this->addkey([
            'OrgID' => (int) $row['OrgID'],
            'hwid' => (string) $row['hwid'],
            'expiration' => $row['expiration'] === '0000-00-00'
                ? ''
                : DateTime::createFromFormat('Y-m-d', (string) $row['expiration'])->format('d-m-Y'),
            'expire' => (int) $row['expire'] === 1,
            'CapabilitiesMask' => (int) $row['CapabilitiesMask'],
            'comment' => trim($comment) !== '' ? trim($comment) : (string) $row['comment'],
        ], $tokenId, $keyid);
    }

    public function deletekey(int $keyid, int $tokenId): bool
    {
        $row = $this->getkey($keyid);
        $createdAt = strtotime((string) $row['createdate']);
        if ($createdAt === false || (time() - $createdAt) > (20 * 60)) {
            throw new RuntimeException('Удаление разрешено только для свежих записей младше 20 минут');
        }

        $deleted = $this->db->where('ID', $keyid)->delete('sgitemkeys');
        if (!$deleted) {
            throw new RuntimeException('Не удалось удалить запись ключа');
        }

        $this->audit($tokenId, 'key.delete', 'key', $keyid, ['hwid' => (string) $row['hwid']]);
        return true;
    }

    public function getorganisations(): array
    {
        return $this->db->orderBy('ID', 'ASC')->get('organisations');
    }

    public function deleteorganisation(int $orgid, int $tokenId): bool
    {
        if ((int) $this->db->where('OrgID', $orgid)->getValue('sgitemkeys', 'count(*)') !== 0) {
            throw new RuntimeException('Невозможно удалить организацию с зарегистрированными ключами');
        }

        $result = $this->db->where('ID', $orgid)->delete('organisations');
        if (!$result) {
            throw new RuntimeException('Не удалось удалить организацию');
        }

        $this->db->insert('ids', ['ID' => $orgid]);
        $this->audit($tokenId, 'org.delete', 'organisation', $orgid, []);
        return true;
    }

    public function addorganisation(string $name, int $tokenId): bool
    {
        $name = trim($name);
        if ($name === '') {
            throw new RuntimeException('Название организации не может быть пустым');
        }

        $this->db->where('Name', $name);
        if ($this->db->has('organisations')) {
            throw new RuntimeException('Невозможно повторно зарегистрировать организацию');
        }

        $id = $this->db->getValue('ids', 'ID');
        $payload = $id === null ? ['Name' => $name] : ['Name' => $name, 'ID' => $id];
        $result = $this->db->insert('organisations', $payload);
        if (!$result) {
            throw new RuntimeException('Не удалось добавить организацию');
        }
        if ($id !== null) {
            $this->db->where('ID', $id)->delete('ids');
        }

        $this->audit($tokenId, 'org.create', 'organisation', (int) $result, ['name' => $name]);
        return true;
    }

    public function audit(?int $tokenId, string $action, string $entityType, ?int $entityId, array $details): void
    {
        $this->db->insert('audit_log', [
            'TokenID' => $tokenId,
            'Action' => $action,
            'EntityType' => $entityType,
            'EntityID' => $entityId,
            'Details' => json_encode($details, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES),
            'CreatedAt' => $this->db->now(),
        ]);
    }

    private function ensureOrganisationExists(int $orgId): void
    {
        $this->db->where('ID', $orgId);
        if (!$this->db->has('organisations')) {
            throw new RuntimeException('Организация не найдена');
        }
    }

    private function tokenLabelById(int $tokenId): string
    {
        if ($tokenId <= 0) {
            return '';
        }
        if (array_key_exists($tokenId, $this->tokenLabelCache)) {
            return $this->tokenLabelCache[$tokenId];
        }

        $label = $this->db->where('ID', $tokenId)->getValue('tokens', 'Label');
        $this->tokenLabelCache[$tokenId] = is_string($label) ? $label : '';
        return $this->tokenLabelCache[$tokenId];
    }

    private function normalizeCapabilitiesMask(mixed $value): int
    {
        if (!is_int($value) && !is_numeric($value)) {
            throw new RuntimeException('Не задана корректная маска возможностей ключа');
        }

        $mask = (int) $value;
        if ($mask < 0 || $mask > self::MAX_CAPABILITIES_MASK) {
            throw new RuntimeException('Маска возможностей ключа содержит неподдерживаемые биты');
        }

        return $mask;
    }

    private function normalizeScopes(array $scopes): array
    {
        $allowed = ['read', 'issue', 'delete', 'admin'];
        $result = [];
        foreach ($scopes as $scope) {
            $scope = trim((string) $scope);
            if ($scope === '' || !in_array($scope, $allowed, true)) {
                continue;
            }
            $result[$scope] = true;
        }
        return array_keys($result);
    }

    private function loadConfig(): array
    {
        $config = [];
        $configFile = __DIR__ . '/config.local.php';
        if (is_file($configFile)) {
            $loaded = require $configFile;
            if (is_array($loaded)) {
                $config = $loaded;
            }
        }

        return [
            'db_host' => $config['db_host'] ?? getenv('SGITEM_KEYGEN_DB_HOST') ?: 'localhost',
            'db_user' => $config['db_user'] ?? getenv('SGITEM_KEYGEN_DB_USER') ?: '',
            'db_password' => $config['db_password'] ?? getenv('SGITEM_KEYGEN_DB_PASSWORD') ?: '',
            'db_name' => $config['db_name'] ?? getenv('SGITEM_KEYGEN_DB_NAME') ?: 'sgitemkeys',
            'require_https' => $config['require_https'] ?? true,
            'allow_insecure_localhost' => $config['allow_insecure_localhost'] ?? true,
            'key_public' => $this->resolveKeyMaterial(
                $config['key_public'] ?? null,
                'SGITEM_KEYGEN_PUBLIC_KEY',
                __DIR__ . '/../keys/activation_public.key'
            ),
            'key_private' => $this->resolveKeyMaterial(
                $config['key_private'] ?? null,
                'SGITEM_KEYGEN_PRIVATE_KEY',
                __DIR__ . '/../keys/activation_private.key'
            ),
        ];
    }

    private function resolveKeyMaterial(mixed $explicitValue, string $envName, string $defaultPath): string
    {
        if (is_string($explicitValue) && trim($explicitValue) !== '') {
            return trim($explicitValue);
        }

        $envValue = getenv($envName);
        if (is_string($envValue) && trim($envValue) !== '') {
            return trim($envValue);
        }

        return $this->readKeyFile($defaultPath);
    }

    private function readKeyFile(string $path): string
    {
        if (!is_file($path)) {
            return '';
        }

        $contents = file_get_contents($path);
        if ($contents === false) {
            return '';
        }

        return preg_replace('/\s+/', '', trim($contents)) ?? '';
    }
}
