<?php
require_once ('class.mysqlidb.php');

class database
{
    private $db;
    const DBHost = "localhost";
    const DBUsername = "sgitemkeys";
    const DBPassword = "sgitemkeys";
    const DBname = "sgitemkeys";
    
    public function __construct()
    {
        $this->db = new MysqliDb(self::DBHost, self::DBUsername, self::DBPassword, self::DBname);
    }
    
    public function validtoken($token)
    {
        $this->db->where("token", $token);
        return $this->db->has("tokens");
    }
    
    public function addkey($keydata)
    {
        $this->db->where("ID", $keydata['OrgID']);
        if(!$this->db->has("organisations"))
            throw new Exception('Ошибка добавления ключа в базу');

        $ExpDateTime = $keydata['expiration'];
        if($keydata['expire'])
        {
            $ExpDateTime = DateTime::createFromFormat('d-m-Y', $ExpDateTime);
            $ExpDateTime = $ExpDateTime->format('Y-m-d');
        }
        else
        {
            $ExpDateTime = '0000-00-00';
        }
        
        $data = Array (
            'OrgID' => $keydata['OrgID'],
            'hwid' => $keydata['hwid'],
            'expiration' => $ExpDateTime,
            'createdate' => $this->db->now(),
            'expire' => $keydata['expire'],
            'sn' => $keydata['sn'],
            'thresolds' => $keydata['thresolds'],
            'lifecounter' => $keydata['lifecounter'],
            'sensortype' => $keydata['sensortype'],
            'deviceclass' => $keydata['deviceclass'],
            'sysinfo' => $keydata['sysinfo'],
            'tthresolds' => $keydata['tthresolds'],
            'tcomp' => $keydata['tcomp'],
            'calibration' => $keydata['calibration'],
			'comment' => '',
            'hash' => ''
        );
		
		$data['hash'] = md5(json_encode($data));
		$data['comment'] = $keydata['comment'];

        $this->db->insert('sgitemkeys', $data);
		return $this->db->count;
    }
    
    public function getkeys($orgid)
    {
        return $this->db->where('OrgID', $orgid)->orderBy('ID', 'ASC')->get('sgitemkeys');
    }
    
    public function deletekey($keyid)
    {
        $this->db->where('createdate >= NOW() - INTERVAL 20 MINUTE')->where('ID', $keyid)->delete('sgitemkeys');
		$result = $this->db->count > 0;
		return $result;
    }
    
    public function getorganisations()
    {
        return $this->db->orderBy('ID', 'ASC')->get('organisations');
    }
    
    public function deleteorganisation($orgid)
    {
        if ($this->db->where('OrgID', $orgid)->getValue('sgitemkeys', 'count(*)') != 0)
            throw new Exception('Невозможно удалить оранизацию с зарегистрированными ключами');
        $result = $this->db->where('ID', $orgid)->delete('organisations');
		if($result)
		{
			$this->db->insert('ids', Array('ID' => $orgid));
		}
		return $result;
    }
    
    public function addorganisation($name)
    {
        $this->db->where("Name", $name);
        if($this->db->has("organisations")) 
            throw new Exception('Невозможно повторно зарегистрировать организацию');
		
		$id = $this->db->getValue('ids', 'ID');
		if($id === null)
			$result = $this->db->insert('organisations', Array('Name' => $name));
		else
			$result = $this->db->insert('organisations', Array('Name' => $name, 'ID' => $id));
		if($result) $this->db->where('ID', $id)->delete('ids');
		return $result;
    }
}
?>