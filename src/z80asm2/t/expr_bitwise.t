#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $dir  = path($0)->dirname;
my $self = path($0)->basename(".t");
capture_ok( "z88dk-z80asm2 -d1 \@$dir/input/$self.lst $dir/input/empty.asm",
    "$dir/expected/$self.txt" );

unlink_testfiles();
done_testing();
