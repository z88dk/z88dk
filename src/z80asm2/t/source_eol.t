#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $dir  = path($0)->dirname;
my $self = path($0)->basename(".t");

# test different file endings, no final newline
for my $end ( "\r", "\r\n", "\n" ) {
    my $text        = join( $end, "line 1", "line 2", "line 3" );
    my $source_file = "$dir/input/$self.asm";
    path($source_file)->spew_raw($text);
    capture_ok( "z88dk-z80asm2 -d1 $source_file", "$dir/expected/$self.txt" );
}

unlink_testfiles();
done_testing();
