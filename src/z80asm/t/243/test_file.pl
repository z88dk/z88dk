#!/usr/bin/env perl

use Modern::Perl;
use Path::Tiny;

@ARGV==2 or die "Usage: $0 file string\n";
my($file, $string) = @ARGV;
my $got = path($file)->slurp_raw;
if( $got eq $string) {
    say "Got $got";
}
else {
    die "Expected $string, got $got\n";
}
