<?php
declare(strict_types=1);

final class KeyCodec
{
    private const CURRENT_FORMAT_VERSION = 3;
    private const MAX_CAPABILITIES_MASK = 0x1FF;

    public static function buildKey(array $payload, string $privateKeyMaterial): string
    {
        if (!function_exists('openssl_pkey_get_private') || !function_exists('openssl_private_encrypt')) {
            throw new RuntimeException('На сервере недоступно расширение OpenSSL');
        }

        $normalizedPrivateKey = self::normalizeKeyMaterial($privateKeyMaterial);
        if ($normalizedPrivateKey === '') {
            throw new RuntimeException('На сервере не настроен приватный ключ для выпуска ключей');
        }

        $jsonPayload = self::buildPayload($payload);
        $privateKey = self::loadPrivateKey($normalizedPrivateKey);
        if ($privateKey === false) {
            throw new RuntimeException('Не удалось загрузить приватный ключ сервера');
        }

        $encoded = '';
        $json = json_encode($jsonPayload, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES);
        $compressedPayload = gzcompress($json, 9);
        if ($compressedPayload === false || $compressedPayload === '') {
            throw new RuntimeException('Не удалось сжать содержимое ключа');
        }
        $compressedPayload = pack('N', strlen($json)) . $compressedPayload;

        $success = openssl_private_encrypt(
            $compressedPayload,
            $encoded,
            $privateKey,
            OPENSSL_PKCS1_PADDING
        );
        if (!$success || $encoded === '') {
            throw new RuntimeException('Не удалось выпустить ключ приватным ключом сервера');
        }

        return base64_encode($encoded);
    }

    public static function checkKey(string $encodedKey, string $publicKeyMaterial): array
    {
        if (!function_exists('openssl_pkey_get_public') || !function_exists('openssl_public_decrypt')) {
            throw new RuntimeException('На сервере недоступно расширение OpenSSL');
        }

        $normalizedPublicKey = self::normalizeKeyMaterial($publicKeyMaterial);
        if ($normalizedPublicKey === '') {
            throw new RuntimeException('На сервере не настроен публичный ключ для проверки ключей');
        }

        $encodedKey = trim($encodedKey);
        if ($encodedKey === '') {
            throw new RuntimeException('Пустой ключ для проверки');
        }

        $cipher = base64_decode($encodedKey, true);
        if ($cipher === false || $cipher === '') {
            throw new RuntimeException('Ключ имеет неверный формат Base64');
        }

        $publicKey = self::loadPublicKey($normalizedPublicKey);
        if ($publicKey === false) {
            throw new RuntimeException('Не удалось загрузить публичный ключ сервера');
        }

        $plain = '';
        $success = openssl_public_decrypt($cipher, $plain, $publicKey, OPENSSL_PKCS1_PADDING);
        if (!$success || $plain === '') {
            throw new RuntimeException('Не удалось проверить ключ публичным ключом сервера');
        }

        if (strlen($plain) < 5) {
            throw new RuntimeException('Содержимое ключа имеет неверный формат');
        }

        $expectedLength = unpack('N', substr($plain, 0, 4))[1];
        $uncompressed = gzuncompress(substr($plain, 4));
        if ($uncompressed === false || $uncompressed === '') {
            throw new RuntimeException('Не удалось распаковать содержимое ключа');
        }
        if ($expectedLength !== strlen($uncompressed)) {
            throw new RuntimeException('Содержимое ключа повреждено');
        }

        try {
            $json = json_decode($uncompressed, true, 512, JSON_THROW_ON_ERROR);
        } catch (JsonException $exception) {
            throw new RuntimeException('Содержимое ключа не является корректным JSON');
        }

        if (!is_array($json)) {
            throw new RuntimeException('Содержимое ключа не является JSON-объектом');
        }

        return self::parsePayload($json);
    }

    private static function buildPayload(array $payload): array
    {
        $jsonPayload = [
            'version' => self::CURRENT_FORMAT_VERSION,
            'caps' => self::readRequiredInt($payload, 'caps'),
            'hwid' => trim(self::readRequiredString($payload, 'hwid')),
            'orgname' => trim(self::readRequiredString($payload, 'orgname')),
            'expiredate' => trim(self::readRequiredString($payload, 'expiredate')),
            'orgid' => self::readRequiredInt($payload, 'orgid'),
            'generatedUtc' => time(),
        ];

        self::parsePayload($jsonPayload);
        return $jsonPayload;
    }

    private static function parsePayload(array $json): array
    {
        $version = array_key_exists('version', $json) ? (int) $json['version'] : -1;
        if ($version !== self::CURRENT_FORMAT_VERSION) {
            throw new RuntimeException('Неподдерживаемая версия формата ключа');
        }

        $capabilitiesMask = self::readRequiredInt($json, 'caps');
        if ($capabilitiesMask < 0 || $capabilitiesMask > self::MAX_CAPABILITIES_MASK) {
            throw new RuntimeException('Маска возможностей в ключе содержит неподдерживаемые биты');
        }

        $organisationName = self::readRequiredString($json, 'orgname');
        $hwid = self::readRequiredString($json, 'hwid');
        $expireDate = self::readRequiredString($json, 'expiredate');
        $organisationId = self::readRequiredInt($json, 'orgid');
        $generatedUtc = self::readOptionalInt($json, 'generatedUtc', 0);

        if (!preg_match('/^[0-9a-f]{40}$/', trim($hwid))) {
            throw new RuntimeException('HWID в ключе имеет неверный формат');
        }
        if ($organisationId <= 0) {
            throw new RuntimeException('ID организации в ключе должен быть положительным');
        }
        if ($generatedUtc < 0) {
            throw new RuntimeException('Время генерации ключа не может быть отрицательным');
        }

        return [
            'organisationName' => $organisationName,
            'organisationId' => $organisationId,
            'hwid' => trim($hwid),
            'expireDate' => $expireDate,
            'capabilitiesMask' => $capabilitiesMask,
            'generatedUtc' => $generatedUtc,
        ];
    }

    private static function readRequiredString(array $json, string $field): string
    {
        if (!array_key_exists($field, $json) || !is_string($json[$field])) {
            throw new RuntimeException("В ключе отсутствует корректное поле '{$field}'");
        }

        return $json[$field];
    }

    private static function readRequiredInt(array $json, string $field): int
    {
        if (!array_key_exists($field, $json) || !is_int($json[$field]) && !is_numeric($json[$field])) {
            throw new RuntimeException("В ключе отсутствует корректное поле '{$field}'");
        }

        return (int) $json[$field];
    }

    private static function readOptionalInt(array $json, string $field, int $default): int
    {
        if (!array_key_exists($field, $json)) {
            return $default;
        }
        if (!is_int($json[$field]) && !is_numeric($json[$field])) {
            throw new RuntimeException("В ключе отсутствует корректное поле '{$field}'");
        }

        return (int) $json[$field];
    }

    private static function normalizeKeyMaterial(string $keyMaterial): string
    {
        $normalized = preg_replace('/-----BEGIN[^-]+-----/', '', $keyMaterial);
        $normalized = preg_replace('/-----END[^-]+-----/', '', (string) $normalized);
        $normalized = preg_replace('/\s+/', '', (string) $normalized);
        return trim((string) $normalized);
    }

    private static function wrapPem(string $keyMaterial, string $type): string
    {
        return sprintf(
            "-----BEGIN %s-----\n%s-----END %s-----\n",
            $type,
            chunk_split($keyMaterial, 64, "\n"),
            $type
        );
    }

    private static function loadPublicKey(string $keyMaterial)
    {
        $publicKey = openssl_pkey_get_public(self::wrapPem($keyMaterial, 'PUBLIC KEY'));
        if ($publicKey !== false) {
            return $publicKey;
        }

        return openssl_pkey_get_public(self::wrapPem($keyMaterial, 'RSA PUBLIC KEY'));
    }

    private static function loadPrivateKey(string $keyMaterial)
    {
        $privateKey = openssl_pkey_get_private(self::wrapPem($keyMaterial, 'PRIVATE KEY'));
        if ($privateKey !== false) {
            return $privateKey;
        }

        return openssl_pkey_get_private(self::wrapPem($keyMaterial, 'RSA PRIVATE KEY'));
    }
}
