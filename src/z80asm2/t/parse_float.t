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

my ( $status, $output ) = parse_source(<<'ASM');
#define VALUE 2
setfloat ieee32
label: FLOAT 1,VALUE+0.5,2+3*4,(2+3)*4,-2**2,2**-2
float pow(2,3),hypot(3,4),fma(2,3,4),sin(PI/2),log(E)
float 0 : module after_float
float -1.5 \ section after_separator
ASM
is( $status, 0, 'parse FLOAT expression lists' );
like(
    $output,
    qr/Directive FLOAT Floats=1,2\.5,14,20,4,0\.25\n/,
    'retain evaluated expressions in order'
);
like(
    $output,
    qr/Directive FLOAT Floats=8,5,10,1,1\n/,
    'distinguish function argument commas from list separators'
);
like(
    $output,
    qr/Directive FLOAT Floats=0\n/,
    'parse a single zero expression'
);
like(
    $output,
    qr/Directive MODULE Names=after_float\n/,
    'parse a statement after a colon'
);
like( $output, qr/Directive FLOAT Floats=-1\.5\n/, 'parse a negative float' );
like(
    $output,
    qr/Directive SECTION Names=after_separator\n/,
    'parse a statement after a backslash'
);

for my $case (
    [ '', qr/Expected a floating-point expression in FLOAT/, 'missing list' ],
    [
        ' ,1',
        qr/Expected a floating-point expression in FLOAT/,
        'leading comma'
    ],
    [
        ' 1,',
        qr/Expected a floating-point expression in FLOAT/,
        'trailing comma'
    ],
    [
        ' 1,,2',
        qr/Expected a floating-point expression in FLOAT/,
        'repeated comma'
    ],
    [ ' 1 2', qr/Unexpected token/, 'missing comma' ],
    [
        ' 1,"text"', qr/Expected a floating-point expression/,
        'string argument'
    ],
    [
        ' 1,(2+)',
        qr/Expected a floating-point expression/,
        'invalid expression'
    ],
    [ ' 1,pow(2)',     qr/Expected ','/,     'missing function argument' ],
    [ ' 1,1/0',        qr/Division by zero/, 'division by zero' ],
    [ ' 1,sqrt(-1)',   qr/Floating-point/,   'function domain error' ],
    [ ' 1,exp(10000)', qr/Floating-point/,   'function range error' ],
    )
{
    ( $status, $output ) = parse_source("float$case->[0]\norg\n");
    isnt( $status, 0, $case->[2] );
    like( $output, $case->[1], "$case->[2] diagnostic" );
    like(
        $output,
        qr/Expected expression after ORG/,
        "$case->[2] recovers on the next line"
    );
}

( $status, $output ) = parse_source("float 1, : org\n");
isnt( $status, 0, 'reject a missing expression before a statement separator' );
like(
    $output,
    qr/Expected a floating-point expression in FLOAT/,
    'report the missing expression'
);
like(
    $output,
    qr/Expected expression after ORG/,
    'recover at the statement separator'
);

unlink_testfiles();
done_testing();
