<?php
error_reporting(0);
require_once ('class.database.php');
header('Content-Type: application/json; charset=utf-8');
$db = new database();
$token = $_SERVER['HTTP_AUTHORIZATION'];
$token = str_replace("token ", "", $token);

$data = json_decode(file_get_contents('php://input'), true);

if ($token != null &&
$db->validtoken($token))
{
    $param = $_GET['p'];
    if ($param == 'orgslist')
    {
        ok($db->getorganisations());
    }
    else if ($param == 'addorg' && isset($data['name']))
    {
        try
        {
            ok($db->addorganisation($data['name']));
        }
        catch(Exception $e)
        {
            err(0, $e->getMessage());
        }
    }
    else if ($param == 'delorg' && isset($data['orgid']))
    {
        try
        {
            ok($db->deleteorganisation($data['orgid']));
        }
        catch(Exception $e)
        {
            err(0, $e->getMessage());
        }
    }
    else if ($param == 'keyslist' && isset($data['orgid']))
    {
        try
        {
            $db = $db->getkeys($data['orgid']);

            $result = new ArrayObject();
            foreach ($db as $k)
            {
                $i = Array(
                    'KeyID' => $k['ID'],
                    'OrgID' => $k['OrgID'],
                    'HWID' => $k['hwid'],
                    'ExpireDate' => $k['expiration'],
                    'Expire' => $k['expire'],
                    'SN' => $k['sn'],
                    'Thresolds' => $k['thresolds'],
                    'LifeCounter' => $k['lifecounter'],
                    'SensorType' => $k['sensortype'],
                    'DeviceClass' => $k['deviceclass'],
                    'SysInfo' => $k['sysinfo'],
                    'TempThresolds' => $k['tthresolds'],
                    'TempCompensation' => $k['tcomp'],
                    'Calibration' => $k['calibration'],
					'CreateDate' => $k['createdate'],
					'Comment' => $k['comment']
                );
                $result->append($i);
            }
            ok((array)$result);
        }
        catch(Exception $e)
        {
            err(0, $e->getMessage());
        }
    }
    else if ($param == 'delkey' && isset($data['keyid']))
    {
        if($db->deletekey($data['keyid']))
            ok(null);
        else
            err(0, "Невозможно удалить ключ");
    }
    else if ($param == 'addkey')
    {
        try
        {
            $arr= Array(
               'OrgID' => $data['OrgID'],
               'hwid' => $data['HWID'],
               'expiration' => $data['ExpireDate'],
               'expire' => $data['Expire'],
               'sn' => $data['SN'],
               'thresolds' => $data['Thresolds'],
               'lifecounter' => $data['LifeCounter'],
               'sensortype' => $data['SensorType'],
               'deviceclass' => $data['DeviceClass'],
               'sysinfo' => $data['SysInfo'],
               'tthresolds' => $data['TempThresolds'],
               'tcomp' => $data['TempCompensation'],
               'calibration' => $data['Calibration'],
			   'comment' => $data['Comment'] 
               );
			if($db->addkey($arr) > 0)
				ok(null);
			else
				err(0, "Не удалось добавить ключ");
        }
        catch(Exception $e)
        {
            err(0, $e->getMessage());
        }
    } 
    else
    {
        err(3, 'Нет доступа');
    }
}
else
{
    err(3, 'Нет доступа');
}

function err($code, $reason)
{
    $d = Array('status' => 400 + $code, 'reason' => $reason);
    echo json_encode($d);
}

function ok($data)
{
    $d = Array('status' => 200, 'result' => $data);
    echo json_encode($d);
}
?>