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

for my $name ( ( map { "WR$_" } 0 .. 6 ), 'CMD' ) {
    my ( $status, $output ) = parse_source(
"label: dMa.$name 1,symbol+2,(3*4) : module after_dma\nsection next_line\n"
    );
    is( $status, 0, "parse DMA.$name" );
    my $canonical = $name eq 'CMD' ? 'WR6' : $name;
    like(
        $output,
        qr/Directive DMA\.\Q$canonical\E Exprs=1,symbol\+2,\(3\*4\)\n/,
        'retain the canonical directive and ordered expressions'
    );
    like(
        $output,
        qr/Directive MODULE Names=after_dma\n/,
        'parse the following statement'
    );
    like(
        $output,
        qr/Directive SECTION Names=next_line\n/,
        'parse the following line'
    );

    ( $status, $output ) =
        parse_source("dma.$name 1, ; continue\n 2,\n 3 \\ module after_dma\n");
    is( $status, 0, "continue DMA.$name across lines" );
    like(
        $output,
        qr/:1: Directive DMA\.\Q$canonical\E Exprs=1,2,3\n/,
        'retain all expressions and the starting line'
    );
    like(
        $output,
        qr/:3: Directive MODULE Names=after_dma\n/,
        'parse the statement after the continued list'
    );

    ( $status, $output ) = parse_source("dma.$name symbol\n");
    is( $status, 0, "parse one expression in DMA.$name" );
    like(
        $output,
        qr/Directive DMA\.\Q$canonical\E Exprs=symbol\n/,
        'retain the single expression'
    );
}

my ( $status, $output ) = parse_source(<<'ASM');
#define VALUE 42
dma.wr0 1,
; skip a comment

#if 0
invalid tokens
#endif
    VALUE+2,
    other=3 : module after_dma
#if other
module leaked
#endif
dma.cmd 7
ASM
is( $status, 0, 'preprocess continued expressions' );
like(
    $output,
    qr/Directive DMA\.WR0 Exprs=1,42\+2,other=3\n/,
    'retain expressions without treating them as constant definitions'
);
unlike( $output, qr/Names=leaked/,
    'do not define continued expression symbols' );
like(
    $output,
    qr/Directive DMA\.WR6 Exprs=7\n/,
    'stop continuation after the final expression'
);

for my $case (
    [ 'dma.wr0',         qr/Expected an expression in DMA\.WR0/ ],
    [ 'dma.wr1 ,1',      qr/Expected an expression in DMA\.WR1/ ],
    [ 'dma.wr2 1,,2',    qr/Expected an expression in DMA\.WR2/ ],
    [ 'dma.wr3 1 2',     qr/Unexpected token/ ],
    [ 'dma.wr4 "text"',  qr/Unexpected/ ],
    [ 'dma.wr5 (1+)',    qr/Unexpected/ ],
    [ "dma.wr6 1,\n,2",  qr/Expected an expression in DMA\.WR6/ ],
    [ 'dma.wr0 1, :',    qr/Expected an expression in DMA\.WR0/ ],
    [ 'dma.wr0 1, \\ :', qr/Expected an expression in DMA\.WR0/ ],
    [ 'dma.wr7 1',       qr/Expected DMA\.WR0 to DMA\.WR6 or DMA\.CMD/ ],
    [ 'dma',             qr/Expected DMA\.WR0 to DMA\.WR6 or DMA\.CMD/ ],
    [ 'dma.',            qr/Expected DMA\.WR0 to DMA\.WR6 or DMA\.CMD/ ],
    [ 'dma.1',           qr/Expected DMA\.WR0 to DMA\.WR6 or DMA\.CMD/ ],
    )
{
    ( $status, $output ) = parse_source("$case->[0]\norg\n");
    isnt( $status, 0, "reject $case->[0]" );
    like( $output, $case->[1], 'report invalid DMA syntax' );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover on the next line'
    );
}

for my $source ( "dma.wr0 1,", "dma.cmd 1,\n; comment\n\n" ) {
    ( $status, $output ) = parse_source($source);
    isnt( $status, 0, 'reject an unfinished continuation at end of file' );
    like(
        $output,
        qr/Expected an expression in DMA\.WR[06]/,
        'report the missing expression'
    );
}

( $status, $output ) = parse_source("dma.wr0 1, : org\n");
isnt( $status, 0, 'reject an empty expression before a separator' );
like(
    $output,
    qr/Expected an expression in DMA\.WR0/,
    'report the missing expression'
);
like(
    $output,
    qr/Expected expression after ORG/,
    'recover at the statement separator'
);

unlink_testfiles();
done_testing();
