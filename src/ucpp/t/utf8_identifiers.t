#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;
use File::Copy;

unlink_testfiles;

my $test_file = "${test}.c";
copy("t/utf8_identifiers.c", $test_file) or die "Cannot copy: $!";

system("z88dk-ucpp $test_file -o ${test}.i 2> ${test}.err");
ok -f "${test}.i", "${test}.i created";
is slurp("${test}.err"), "", "no diagnostics";

my %r;
for my $line (split /\n/, slurp("${test}.i")) {
    next unless $line =~ /^\s*(R_\w+)\s*(.*?)\s*$/;
    my ($tag, $text) = ($1, $2);
    $text =~ s/\s+/ /g;
    $text =~ s/\( /(/g;
    $text =~ s/ \)/)/g;
    $r{$tag} = $text;
}

# the bytes below are the UTF-8 source of the test file
is $r{R_STRING},    "\"caf\xc3\xa9 \xc3\xbc\"", "a string literal keeps its UTF-8 bytes";
is $r{R_CHAR},      "'a'",                      "a character literal";
is $r{R_MACRO},     "3",                        "a macro with a non-ASCII name";
is $r{R_PARAMS},    "((1) + (2))",              "non-ASCII macro parameters";
is $r{R_STRINGIFY}, "\"gr\xc3\xb6\xc3\x9fe\"",  "# of a non-ASCII name";
is $r{R_PASTE},     "gr\xc3\xbc\xc3\x9fe",      "## joins non-ASCII pieces";
is $r{R_IFDEF},     "yes",                      "#ifdef of a non-ASCII name";
like slurp("${test}.i"), qr/int\s+na\xc3\xafve\s*=\s*3\s*;/, "a non-ASCII identifier passes through, and its macro expands";

unlink_testfiles;
done_testing;
