#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $depth = 130;
my @files = map { "${test}_include_$_.asm" } 0 .. $depth - 1;
for my $i ( 0 .. $depth - 1 ) {
    my $text = $i + 1 < $depth ? "include \"$files[$i + 1]\"\n" : "";
    $text .= "defb $i\n";
    path( $files[$i] )->spew_raw($text);
}
run_ok("$z80asm -d4 $files[0] > $test.out 2>&1");
my $output = path("$test.out")->slurp;
my @values = $output =~ /^\Q${test}_include_\E\d+\.asm:\d+: defb (\d+)\s*$/mg;
is_deeply(
    \@values,
    [ reverse 0 .. $depth - 1 ],
    "Nested includes grow the stack and resume each parent"
);

my $source = "${test}_macros.asm";
my $text   = "";
for my $i ( 0 .. $depth - 1 ) {
    $text .= "macro M$i\n";
    $text .= "M" . ( $i + 1 ) . "\n" if $i + 1 < $depth;
    $text .= "defb $i\nexitm\ndefb 999\nendm\n";
}
$text .= "M0\nM0\ndefb 777\n";
path($source)->spew_raw($text);
run_ok("$z80asm -d4 $source > $test.out 2>&1");
$output = path("$test.out")->slurp;
@values = $output =~ /^\Q$source\E:\d+: defb (\d+)\s*$/mg;
is_deeply(
    \@values,
    [ ( reverse 0 .. $depth - 1 ), ( reverse 0 .. $depth - 1 ), 777 ],
    "Nested macros grow the stack and reset reused EXITM entries"
);

$source = "${test}_defines.asm";
$text   = "";
for my $i ( 0 .. $depth - 1 ) {
    my $value = $i + 1 < $depth ? "D" . ( $i + 1 ) : "42";
    $text .= "define D$i = $value\n";
}
$text .= "defb D0\ndefb 777\n";
path($source)->spew_raw($text);
run_ok("$z80asm -d4 $source > $test.out 2>&1");
$output = path("$test.out")->slurp;
@values = $output =~ /^\Q$source\E:\d+: defb (\d+)\s*$/mg;
is_deeply(
    \@values,
    [ 42, 777 ],
    "Nested defines grow the stack and resume file input"
);

unlink_testfiles();
done_testing();
