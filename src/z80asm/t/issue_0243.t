#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

# https://github.com/z88dk/z88dk/issues/243
# accept .rel files as input to the assembler

# need to pass our PERL executable to the Makefile
# because the Makefile rules will invoke Perl internally
# and it fails on Windows because a different Perl executable is called
( my $perl = $^X ) =~ tr{\\}{/};
run_ok("make -C t/243 PERL=$perl");

if ( Test::More->builder->is_passing ) {
    run_ok("make -C t/243 PERL=$perl clean");
}

unlink_testfiles;
done_testing;
