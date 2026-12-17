#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $dir  = path($0)->dirname;
my $self = path($0)->basename(".t");

for my $test_file ( path("dev/cpu")->children(qr/^cpu_test_.*_ok\.asm$/) ) {
    next if $test_file =~ /_ixiy_/;
    $test_file =~ /cpu_test_(.*)_ok\.asm/ and my $cpu = $1;
    if ( $cpu ne 'z80_strict' ) {
        note "$cpu - $test_file - TEST SKIPPED FOR NOW";
        next;
    }

    note "$cpu - $test_file";
    capture_ok( "$z80asm -d5 $test_file", "$dir/expected/$self-$cpu.txt" );
}

unlink_testfiles();
done_testing();
