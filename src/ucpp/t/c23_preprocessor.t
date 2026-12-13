#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;
use File::Copy;

unlink_testfiles;

my $test_file = "${test}.c";
copy("t/c23_preprocessor.c", $test_file) or die "Cannot copy: $!";

system("z88dk-ucpp $test_file -o ${test}.i 2> ${test}.err");
ok -f "${test}.i", "${test}.i created";
is slurp("${test}.err"), "", "no diagnostics";

# one result line per tag, whitespace collapsed
my %r;
for my $line (split /\n/, slurp("${test}.i")) {
    next unless $line =~ /^\s*(R_\w+)\s*(.*?)\s*$/;
    my ($tag, $text) = ($1, $2);
    $text =~ s/\s+/ /g;
    $text =~ s/\( /(/g;
    $text =~ s/ \)/)/g;
    $r{$tag} = $text;
}

is $r{R_ELIFDEF},    "ok", "#elifdef takes its branch";
is $r{R_ELIFNDEF},   "ok", "#elifndef takes its branch";
is $r{R_FIRST},      "ok", "a later #elifdef is skipped after a taken branch";
is $r{R_CHAIN},      "ok", "#elifdef/#elifndef in a chain that reaches #else";
is $r{R_COUNTER},    "0 1 2", "__COUNTER__ counts up";
is $r{R_HAS_COUNTER}, "ok", "defined(__COUNTER__)";
is $r{R_SUM1}, "(1)",       "__VA_OPT__: variable arguments omitted";
is $r{R_SUM2}, "(1 + 2)",   "__VA_OPT__: one variable argument";
is $r{R_SUM3}, "(1 + 2, 3)","__VA_OPT__: several variable arguments";
is $r{R_SUM4}, "(1)",       "__VA_OPT__: variable argument present but empty";
is $r{R_F1},   "f(1)",      "__VA_OPT__(,) dropped";
is $r{R_F2},   "f(1 , 2, 3)", "__VA_OPT__(,) kept";
is $r{R_G1},   "g(0)",      "__VA_OPT__ in a macro with only ...: no arguments";
is $r{R_G2},   "g(0 , 5, 6)", "__VA_OPT__ in a macro with only ...: arguments";
is $r{R_H1},   "a",         "x ## __VA_OPT__(_yes) with no arguments";
is $r{R_H2},   "a_yes",     "x ## __VA_OPT__(_yes) with an argument";
ok !defined($r{R_N1}) || $r{R_N1} eq "" || $r{R_N1} !~ /first/, "two groups, none kept";
like $r{R_N2}, qr/first second/, "two groups, both kept";

unlink_testfiles;
done_testing;
