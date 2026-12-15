#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

sub parse_source {
    my ($source) = @_;
    my $file = tempname('.asm');
    path($file)->spew_utf8($source);
    my $output = capture_merged { system( $z80asm, '-d5', $file ); };
    my $status = $?;
    $output =~ s/\r\n/\n/g;
    return ( $status, $output );
}

my @families = (
    [ 'DEFW',    qw(DEFW DW WORD) ],
    [ 'DEFW_BE', qw(DEFW_BE DW_BE DEFDB DDB WORD_BE) ],
    [ 'DEFP',    qw(DEFP DP PTR) ],
    [ 'DEFQ',    qw(DEFQ DQ DWORD) ],
);

for my $family (@families) {
    my ( $canonical, @spellings ) = @$family;
    for my $spelling (@spellings) {
        my $source =
            lc($spelling) . " 1, (end-start), -3 : module after_data\n";
        my ( $status, $output ) = parse_source($source);
        is( $status, 0, "$spelling parses" );
        like(
            $output,
            qr/Directive \Q$canonical\E Exprs=1,\(end-start\),-3\n/,
            "$spelling retains ordered expressions under $canonical"
        );
        like(
            $output,
            qr/Directive MODULE Names=after_data\n/,
            "$spelling leaves the following statement"
        );
    }
}

my ( $status, $output ) = parse_source(<<'ASM');
#define VALUE 42
label: defw VALUE \ defq 9
ASM
is( $status, 0, 'parse a label and backslash-separated data directives' );
like( $output, qr/Directive DEFW Exprs=42\n/,
    'expand a predefined expression' );
like( $output, qr/Directive DEFQ Exprs=9\n/, 'parse a single expression' );

for my $family (@families) {
    my ( $canonical, @spellings ) = @$family;
    my $spelling = $spellings[-1];
    for my $case (
        [ '', qr/Expected an expression in \Q$canonical\E/, 'missing list' ],
        [
            ' ,1', qr/Expected an expression in \Q$canonical\E/,
            'leading comma'
        ],
        [
            ' 1,',
            qr/Expected an expression in \Q$canonical\E/,
            'trailing comma'
        ],
        [
            ' 1,,2',
            qr/Expected an expression in \Q$canonical\E/,
            'repeated comma'
        ],
        [ ' 1,(2+)', qr/Unexpected/,       'invalid expression' ],
        [ ' 1 2',    qr/Unexpected token/, 'missing comma' ],
        [ ' "x"',    qr/Unexpected/,       'string argument' ],
        )
    {
        ( $status, $output ) = parse_source("$spelling$case->[0]\norg\n");
        isnt( $status, 0, "$spelling $case->[2]" );
        like( $output, $case->[1], "$spelling $case->[2] diagnostic" );
        like(
            $output,
            qr/Expected expression after ORG/,
            "$spelling $case->[2] recovers on the next line"
        );
    }
}

unlink_testfiles();
done_testing();
