<?php
declare(strict_types=1);

final class KeyCodec
{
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

        $publicKey = openssl_pkey_get_public(self::wrapPem($normalizedPublicKey, 'PUBLIC KEY'));
        if ($publicKey === false) {
            throw new RuntimeException('Не удалось загрузить публичный ключ сервера');
        }

        $plain = '';
        $success = openssl_public_decrypt($cipher, $plain, $publicKey, OPENSSL_PKCS1_PADDING);
        if (!$success || $plain === '') {
            throw new RuntimeException('Не удалось проверить ключ публичным ключом сервера');
        }

        try {
            $json = json_decode($plain, true, 512, JSON_THROW_ON_ERROR);
        } catch (JsonException $exception) {
            throw new RuntimeException('Содержимое ключа не является корректным JSON');
        }

        if (!is_array($json)) {
            throw new RuntimeException('Содержимое ключа не является JSON-объектом');
        }

        return self::parsePayload($json);
    }

    private static function parsePayload(array $json): array
    {
        $version = array_key_exists('version', $json) ? (int) $json['version'] : 1;
        if ($version !== 1 && $version !== 2) {
            throw new RuntimeException('Неподдерживаемая версия формата ключа');
        }

        $requiredBoolFields = [
            'sn',
            'Thresholds',
            'lifecounter',
            'sensortype',
            'deviceclass',
            'calibration',
            'sysinfo',
            'tThresholds',
            'tcomp',
        ];
        foreach ($requiredBoolFields as $field) {
            if (!array_key_exists($field, $json) || !is_bool($json[$field])) {
                throw new RuntimeException("В ключе отсутствует корректное поле '{$field}'");
            }
        }

        $organisationName = self::readRequiredString($json, 'orgname');
        $hwid = self::readRequiredString($json, 'hwid');
        $expireDate = self::readRequiredString($json, 'expiredate');
        $organisationId = self::readRequiredInt($json, 'orgid');

        if (!preg_match('/^[0-9a-f]{40}$/', trim($hwid))) {
            throw new RuntimeException('HWID в ключе имеет неверный формат');
        }
        if ($organisationId <= 0) {
            throw new RuntimeException('ID организации в ключе должен быть положительным');
        }

        return [
            'organisationName' => $organisationName,
            'organisationId' => $organisationId,
            'hwid' => trim($hwid),
            'expireDate' => $expireDate,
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
        if (!array_key_exists($field, $json) || !is_int($json[$field])) {
            throw new RuntimeException("В ключе отсутствует корректное поле '{$field}'");
        }

        return $json[$field];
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
}
