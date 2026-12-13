#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $dir  = path($0)->dirname;
my $self = path($0)->basename(".t");
capture_ok( "$z80asm -d1 \@$dir/input/$self.lst $dir/input/empty.asm",
    "$dir/expected/$self.txt" );

unlink_testfiles();
done_testing();
