#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $dir  = path($0)->dirname;
my $self = path($0)->basename(".t");
capture_ok( "z88dk-z80asm2 -d4 -DD1=1 -DD2=2 -DD3=3 $dir/input/$self.asm",
    "$dir/expected/$self.txt" );

unlink_testfiles();
done_testing();
