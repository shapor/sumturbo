#!/usr/bin/env php
<?php
/**
 * PHP Implementation
 * Line-by-line with fgets() and explode()
 */

if ($argc != 2) {
    fwrite(STDERR, "Usage: {$argv[0]} <filename>\n");
    exit(1);
}

$filename = $argv[1];
$fp = fopen($filename, 'r');

if (!$fp) {
    fwrite(STDERR, "Error: Cannot open file {$filename}\n");
    exit(1);
}

// Use BCMath for arbitrary precision (avoid float issues)
$total_in = '0';
$total_out = '0';

while (($line = fgets($fp)) !== false) {
    $parts = explode(' ', trim($line));
    $total_in = bcadd($total_in, $parts[0]);
    $total_out = bcadd($total_out, $parts[1]);
}

fclose($fp);

echo "{$total_in} {$total_out}\n";
?>
