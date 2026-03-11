<?php
declare(strict_types=1);

require_once 'class.database.php';

header('Content-Type: application/json; charset=utf-8');

$db = new database();
$token = getBearerToken();
$data = json_decode(file_get_contents('php://input'), true);
if (!is_array($data)) {
    $data = [];
}

if ($token === '' || !$db->validtoken($token)) {
    respondError(403, 'Нет доступа');
}

$param = $_GET['p'] ?? '';

try {
    switch ($param) {
    case 'orgslist':
        respondOk($db->getorganisations());
        break;

    case 'addorg':
        requireField($data, 'name');
        respondOk($db->addorganisation(trim((string) $data['name'])));
        break;

    case 'delorg':
        requireField($data, 'orgid');
        respondOk($db->deleteorganisation((int) $data['orgid']));
        break;

    case 'keyslist':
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
            ];
        }
        respondOk($result);
        break;

    case 'delkey':
        requireField($data, 'keyid');
        if ($db->deletekey((int) $data['keyid'])) {
            respondOk(null);
            break;
        }
        respondError(400, 'Невозможно удалить ключ');
        break;

    case 'addkey':
        $required = ['OrgID', 'HWID', 'ExpireDate', 'Expire', 'SN', 'Thresholds', 'LifeCounter', 'SensorType',
            'DeviceClass', 'SysInfo', 'TempThresholds', 'TempCompensation', 'Calibration', 'Comment'];
        foreach ($required as $field) {
            requireField($data, $field);
        }

        $payload = [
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
        ];

        if ($db->addkey($payload) > 0) {
            respondOk(null);
            break;
        }

        respondError(400, 'Не удалось добавить ключ');
        break;

    default:
        respondError(403, 'Нет доступа');
    }
} catch (Throwable $exception) {
    respondError(400, $exception->getMessage());
}

function getBearerToken(): string
{
    $header = $_SERVER['HTTP_AUTHORIZATION'] ?? '';
    if (stripos($header, 'token ') === 0) {
        return trim(substr($header, 6));
    }
    return trim($header);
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
    echo json_encode(['status' => $httpCode, 'reason' => $reason], JSON_UNESCAPED_UNICODE);
    exit;
}

function respondOk($data): void
{
    http_response_code(200);
    echo json_encode(['status' => 200, 'result' => $data], JSON_UNESCAPED_UNICODE);
    exit;
}
