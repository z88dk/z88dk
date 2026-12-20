#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $dir  = path($0)->dirname;
my $self = path($0)->basename(".t");

for my $test_file (
    sort( path("dev/cpu")->children(qr/^cpu_test_.*_ok\.asm$/) ) )
{
    my $ixiy = $test_file =~ /_ixiy_/ ? "-IXIY" : "";
    $test_file =~ /cpu_test_(.*)_ok\.asm/ and my $cpu = $1;
    note "$cpu - $test_file";
    next unless $cpu eq 'z80';    # only test z80 cpu for now
    capture_ok( "$z80asm $ixiy -d6 $test_file",
        "$dir/expected/$self-$cpu.txt" );
}

unlink_testfiles();
done_testing();
