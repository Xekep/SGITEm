<?php
declare(strict_types=1);

require_once 'class.database.php';
require_once 'class.keycodec.php';

header('Content-Type: application/json; charset=utf-8');
header('X-Content-Type-Options: nosniff');

try {
    $db = new database();
    enforceTransport($db);

    $tokenValue = getBearerToken();
    $actor = $db->findToken($tokenValue);
    if ($actor === null) {
        respondError(401, 'Токен не найден или отключён');
    }

    $param = trim((string) ($_GET['p'] ?? ''));
    $method = strtoupper((string) ($_SERVER['REQUEST_METHOD'] ?? 'GET'));
    $data = readJsonBody();

    switch ($param) {
    case 'ping':
        requireMethod($method, ['GET']);
        requireScope($db, $actor, 'read');
        respondOk([
            'serverTime' => gmdate('c'),
            'actor' => [
                'id' => (int) $actor['ID'],
                'label' => (string) $actor['Label'],
                'scopes' => array_values(array_filter(array_map('trim', explode(',', (string) ($actor['Scopes'] ?? ''))))),
                'scopesText' => $db->scopesText($actor),
            ],
            'capabilities' => [
                'checkKey' => $db->hasPublicKey(),
            ],
        ]);
        break;

    case 'orgslist':
        requireMethod($method, ['GET']);
        requireScope($db, $actor, 'read');
        respondOk($db->getorganisations());
        break;

    case 'tokenslist':
        requireMethod($method, ['GET']);
        requireScope($db, $actor, 'admin');
        respondOk([
            'currentActorId' => (int) $actor['ID'],
            'tokens' => $db->gettokens(),
        ]);
        break;

    case 'addorg':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'issue');
        requireField($data, 'name');
        $db->addorganisation((string) $data['name'], (int) $actor['ID']);
        respondOk(null);
        break;

    case 'delorg':
        requireMethod($method, ['POST', 'DELETE']);
        requireScope($db, $actor, 'delete');
        requireField($data, 'orgid');
        $db->deleteorganisation((int) $data['orgid'], (int) $actor['ID']);
        respondOk(null);
        break;

    case 'keyslist':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'read');
        requireField($data, 'orgid');
        $keys = $db->getkeys((int) $data['orgid']);
        $result = [];
        foreach ($keys as $key) {
            $result[] = [
                'KeyID' => (int) $key['ID'],
                'OrgID' => (int) $key['OrgID'],
                'HWID' => (string) $key['hwid'],
                'ExpireDate' => (string) $key['expiration'],
                'Expire' => (bool) $key['expire'],
                'SN' => (bool) $key['sn'],
                'Thresholds' => (bool) $key['Thresholds'],
                'LifeCounter' => (bool) $key['lifecounter'],
                'SensorType' => (bool) $key['sensortype'],
                'DeviceClass' => (bool) $key['deviceclass'],
                'SysInfo' => (bool) $key['sysinfo'],
                'TempThresholds' => (bool) $key['tThresholds'],
                'TempCompensation' => (bool) $key['tcomp'],
                'Calibration' => (bool) $key['calibration'],
                'CreateDate' => (string) $key['createdate'],
                'Comment' => (string) $key['comment'],
                'Revoked' => (bool) ($key['Revoked'] ?? 0),
                'RevokedAt' => (string) ($key['RevokedAt'] ?? ''),
                'RevokedReason' => (string) ($key['RevokedReason'] ?? ''),
                'ReissueSourceKeyID' => (int) ($key['ReissueSourceKeyID'] ?? 0),
                'CreatedBy' => (string) ($key['CreatedBy'] ?? ''),
                'RevokedBy' => (string) ($key['RevokedBy'] ?? ''),
                'StatusText' => ((int) ($key['Revoked'] ?? 0) === 1) ? 'Отозван' : 'Активен',
            ];
        }
        respondOk($result);
        break;

    case 'checkkey':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'read');
        requireField($data, 'key');
        respondOk(KeyCodec::checkKey((string) $data['key'], $db->publicKey()));
        break;

    case 'addkey':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'issue');
        foreach (['OrgID', 'HWID', 'ExpireDate', 'Expire', 'SN', 'Thresholds', 'LifeCounter', 'SensorType',
                     'DeviceClass', 'SysInfo', 'TempThresholds', 'TempCompensation', 'Calibration', 'Comment'] as $field) {
            requireField($data, $field);
        }
        $db->addkey([
            'OrgID' => (int) $data['OrgID'],
            'hwid' => (string) $data['HWID'],
            'expiration' => (string) $data['ExpireDate'],
            'expire' => (bool) $data['Expire'],
            'sn' => (bool) $data['SN'],
            'Thresholds' => (bool) $data['Thresholds'],
            'lifecounter' => (bool) $data['LifeCounter'],
            'sensortype' => (bool) $data['SensorType'],
            'deviceclass' => (bool) $data['DeviceClass'],
            'sysinfo' => (bool) $data['SysInfo'],
            'tThresholds' => (bool) $data['TempThresholds'],
            'tcomp' => (bool) $data['TempCompensation'],
            'calibration' => (bool) $data['Calibration'],
            'comment' => (string) $data['Comment'],
        ], (int) $actor['ID']);
        respondOk(null);
        break;

    case 'reissuekey':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'issue');
        requireField($data, 'keyid');
        $newId = $db->reissuekey((int) $data['keyid'], (string) ($data['comment'] ?? ''), (int) $actor['ID']);
        respondOk(['keyId' => $newId]);
        break;

    case 'revokekey':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'delete');
        requireField($data, 'keyid');
        requireField($data, 'reason');
        $db->revokekey((int) $data['keyid'], (string) $data['reason'], (int) $actor['ID']);
        respondOk(null);
        break;

    case 'restorekey':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'delete');
        requireField($data, 'keyid');
        $db->restorekey((int) $data['keyid'], (int) $actor['ID']);
        respondOk(null);
        break;

    case 'delkey':
        requireMethod($method, ['POST', 'DELETE']);
        requireScope($db, $actor, 'delete');
        requireField($data, 'keyid');
        $db->deletekey((int) $data['keyid'], (int) $actor['ID']);
        respondOk(null);
        break;

    case 'addtoken':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'admin');
        requireField($data, 'label');
        requireField($data, 'scopes');
        $token = $db->createToken(
            (string) $data['label'],
            is_array($data['scopes']) ? $data['scopes'] : explode(',', (string) $data['scopes']),
            (string) ($data['comment'] ?? ''),
            (int) $actor['ID']);
        respondOk($token, 201);
        break;

    case 'settokenactive':
        requireMethod($method, ['POST']);
        requireScope($db, $actor, 'admin');
        requireField($data, 'tokenid');
        requireField($data, 'active');
        $db->settokenactive((int) $data['tokenid'], (bool) $data['active'], (int) $actor['ID']);
        respondOk(null);
        break;

    default:
        respondError(404, 'Метод API не найден');
    }
} catch (RuntimeException $exception) {
    respondError(422, $exception->getMessage());
} catch (Throwable $exception) {
    respondError(500, $exception->getMessage());
}

function enforceTransport(database $db): void
{
    if (!$db->requireHttps()) {
        return;
    }
    if (isHttpsRequest()) {
        return;
    }
    if ($db->allowInsecureLocalhost() && isLocalRequest()) {
        return;
    }
    respondError(426, 'API требует HTTPS');
}

function isHttpsRequest(): bool
{
    if (!empty($_SERVER['HTTPS']) && strtolower((string) $_SERVER['HTTPS']) !== 'off') {
        return true;
    }
    if ((string) ($_SERVER['SERVER_PORT'] ?? '') === '443') {
        return true;
    }
    return strtolower((string) ($_SERVER['HTTP_X_FORWARDED_PROTO'] ?? '')) === 'https';
}

function isLocalRequest(): bool
{
    $addr = (string) ($_SERVER['REMOTE_ADDR'] ?? '');
    return $addr === '127.0.0.1' || $addr === '::1';
}

function getBearerToken(): string
{
    $header = $_SERVER['HTTP_AUTHORIZATION'] ?? '';
    if (stripos($header, 'token ') === 0) {
        return trim(substr($header, 6));
    }
    if (stripos($header, 'bearer ') === 0) {
        return trim(substr($header, 7));
    }
    return trim((string) $header);
}

function readJsonBody(): array
{
    $raw = file_get_contents('php://input');
    if ($raw === false || trim($raw) === '') {
        return [];
    }
    $decoded = json_decode($raw, true);
    if (!is_array($decoded)) {
        respondError(400, 'Некорректный JSON в теле запроса');
    }
    return $decoded;
}

function requireMethod(string $actualMethod, array $allowed): void
{
    if (!in_array($actualMethod, $allowed, true)) {
        respondError(405, 'Метод HTTP не разрешён');
    }
}

function requireScope(database $db, array $actor, string $scope): void
{
    if (!$db->tokenHasScope($actor, $scope)) {
        respondError(403, 'Недостаточно прав для операции');
    }
}

function requireField(array $data, string $field): void
{
    if (!array_key_exists($field, $data)) {
        throw new RuntimeException("Отсутствует поле {$field}");
    }
}

function respondError(int $httpCode, string $reason): void
{
    http_response_code($httpCode);
    echo json_encode([
        'status' => $httpCode,
        'reason' => $reason,
        'error' => ['message' => $reason],
    ], JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES);
    exit;
}

function respondOk($data, int $httpCode = 200): void
{
    http_response_code($httpCode);
    echo json_encode([
        'status' => $httpCode,
        'result' => $data,
    ], JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES);
    exit;
}
