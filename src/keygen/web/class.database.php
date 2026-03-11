<?php
declare(strict_types=1);

require_once 'class.mysqlidb.php';

class database
{
    private MysqliDb $db;

    public function __construct()
    {
        $config = $this->loadConfig();
        $host = $config['db_host'] ?? 'localhost';
        $user = $config['db_user'] ?? '';
        $password = $config['db_password'] ?? '';
        $name = $config['db_name'] ?? 'sgitemkeys';

        if ($user === '' || $password === '') {
            throw new RuntimeException('Не заданы параметры подключения к базе данных keygen');
        }

        $this->db = new MysqliDb($host, $user, $password, $name);
    }

    public function validtoken(string $token): bool
    {
        $token = trim($token);
        if ($token === '') {
            return false;
        }
        $this->db->where('Token', $token);
        return $this->db->has('tokens');
    }

    public function addkey(array $keydata): int
    {
        $this->db->where('ID', $keydata['OrgID']);
        if (!$this->db->has('organisations')) {
            throw new RuntimeException('Ошибка добавления ключа: организация не найдена');
        }

        $expiration = '0000-00-00';
        if (!empty($keydata['expire'])) {
            $date = DateTime::createFromFormat('d-m-Y', (string) $keydata['expiration']);
            if ($date === false) {
                throw new RuntimeException('Некорректная дата истечения ключа');
            }
            $expiration = $date->format('Y-m-d');
        }

        $data = [
            'OrgID' => (int) $keydata['OrgID'],
            'hwid' => (string) $keydata['hwid'],
            'expiration' => $expiration,
            'createdate' => $this->db->now(),
            'expire' => (int) !empty($keydata['expire']),
            'sn' => (int) !empty($keydata['sn']),
            'Thresholds' => (int) !empty($keydata['Thresholds']),
            'lifecounter' => (int) !empty($keydata['lifecounter']),
            'sensortype' => (int) !empty($keydata['sensortype']),
            'deviceclass' => (int) !empty($keydata['deviceclass']),
            'sysinfo' => (int) !empty($keydata['sysinfo']),
            'tThresholds' => (int) !empty($keydata['tThresholds']),
            'tcomp' => (int) !empty($keydata['tcomp']),
            'calibration' => (int) !empty($keydata['calibration']),
            'comment' => (string) ($keydata['comment'] ?? ''),
        ];
        $data['hash'] = md5(json_encode($data, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES));

        $this->db->insert('sgitemkeys', $data);
        return $this->db->count;
    }

    public function getkeys(int $orgid): array
    {
        return $this->db->where('OrgID', $orgid)->orderBy('ID', 'ASC')->get('sgitemkeys');
    }

    public function deletekey(int $keyid): bool
    {
        $this->db->where('createdate >= NOW() - INTERVAL 20 MINUTE')
            ->where('ID', $keyid)
            ->delete('sgitemkeys');
        return $this->db->count > 0;
    }

    public function getorganisations(): array
    {
        return $this->db->orderBy('ID', 'ASC')->get('organisations');
    }

    public function deleteorganisation(int $orgid): bool
    {
        if ((int) $this->db->where('OrgID', $orgid)->getValue('sgitemkeys', 'count(*)') !== 0) {
            throw new RuntimeException('Невозможно удалить организацию с зарегистрированными ключами');
        }

        $result = $this->db->where('ID', $orgid)->delete('organisations');
        if ($result) {
            $this->db->insert('ids', ['ID' => $orgid]);
        }
        return (bool) $result;
    }

    public function addorganisation(string $name): bool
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
        if ($result && $id !== null) {
            $this->db->where('ID', $id)->delete('ids');
        }
        return (bool) $result;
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
        ];
    }
}
