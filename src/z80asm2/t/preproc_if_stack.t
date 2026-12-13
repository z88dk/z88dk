#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $depth  = 130;
my $source = "${test}.asm";
for my $directive ( "if 1", "ifdef PRESENT", "ifndef ABSENT" ) {
    for my $active ( 0, 1 ) {
        my $text = "define PRESENT\nif $active\n";
        $text .= "$directive\n" x $depth;
        $text .= "defb 42\n";
        $text .= "else\ndefb 999\nendif\n" x $depth;
        $text .= "else\ndefb 7\nendif\n";
        $text .= "if 0\ndefb 999\nelif 1\ndefb 8\nelse\ndefb 999\nendif\n";
        $text .= "defb 777\n";
        path($source)->spew_raw($text);
        run_ok("$z80asm -d4 $source > $test.out 2>&1");
        my $output = path("$test.out")->slurp;
        my @values = $output =~ /^\Q$source\E:\d+: defb (\d+)\s*$/mg;
        is_deeply(
            \@values,
            [ $active ? 42 : 7, 8, 777 ],
            "$directive grows the conditional stack with parent active $active"
        );
    }
}

path($source)->spew_raw( "if 1\n" x $depth );
run_ok("$z80asm -d4 $source > $test.out 2>&1");
my $output = path("$test.out")->slurp;
like(
    $output,
    qr/\Q$source\E:$depth:.*Unclosed IF-ENDIF block in file/,
    "Unclosed nested blocks report the top frame"
);

unlink_testfiles();
done_testing();
