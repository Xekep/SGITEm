<?php
declare(strict_types=1);

require_once 'class.database.php';

if (PHP_SAPI !== 'cli') {
    fwrite(STDERR, "This script must be run from CLI.\n");
    exit(1);
}

$label = $argv[1] ?? 'Initial admin token';
$comment = $argv[2] ?? 'Bootstrap token';

try {
    $db = new database();
    $token = $db->createToken($label, ['admin', 'read', 'issue', 'delete'], $comment, null);
    fwrite(STDOUT, "Admin token created successfully.\n");
    fwrite(STDOUT, "Label: {$token['Label']}\n");
    fwrite(STDOUT, "Scopes: {$token['Scopes']}\n");
    fwrite(STDOUT, "Token: {$token['Token']}\n");
    fwrite(STDOUT, "Store it now. The plain token will not be shown again.\n");
    exit(0);
} catch (Throwable $exception) {
    fwrite(STDERR, 'ERROR: ' . $exception->getMessage() . "\n");
    exit(1);
}
