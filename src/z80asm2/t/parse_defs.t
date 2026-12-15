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
#define COUNT 4
defs COUNT
ds 6
ds size+1, (fill-2)
defs 7, -1
DEFS 10, "hello"
DS 0, ""
ds 5, "a\n\"b"
defs 2 : module after_defs
label: ds 3, 255 \ section after_ds
ASM
is( $status, 0, 'parse DEFS and DS forms' );
like( $output, qr/Directive DEFS Exprs=4\n/, 'retain the count expression' );
like( $output, qr/Directive DEFS Exprs=6\n/, 'parse DS with a count' );
like(
    $output,
    qr/Directive DEFS Exprs=size\+1,\(fill-2\)\n/,
    'retain both expressions for DS'
);
like(
    $output,
    qr/Directive DEFS Exprs=7,-1\n/,
    'retain both expressions for DEFS'
);
like(
    $output,
    qr/Directive DEFS Exprs=10 String="hello"\n/,
    'retain the string operand'
);
like(
    $output,
    qr/Directive DEFS Exprs=0 String=""\n/,
    'retain an empty string operand'
);
like(
    $output,
    qr/Directive DEFS Exprs=5 String="a\\n\\"b"\n/,
    'retain escaped string characters'
);
like(
    $output,
    qr/Directive MODULE Names=after_defs\n/,
    'parse a statement after DEFS'
);
like( $output, qr/Directive DEFS Exprs=3,255\n/, 'parse DS after a label' );
like(
    $output,
    qr/Directive SECTION Names=after_ds\n/,
    'parse a statement after DS'
);

for my $case (
    [ "defs\n",  qr/Expected an expression after DEFS/, 'missing count' ],
    [ "ds ,1\n", qr/Unexpected/,                        'invalid count' ],
    [
        "defs 1,\n", qr/Expected an expression or string after ',' in DEFS/,
        'missing fill'
    ],
    [ "ds 1, (2+)\n",   qr/Unexpected/,       'invalid fill expression' ],
    [ "defs 1,2,3\n",   qr/Unexpected token/, 'extra fill argument' ],
    [ "ds 1,\"x\" 2\n", qr/Unexpected token/, 'extra token after string' ],
    )
{
    ( $status, $output ) = parse_source( $case->[0] . "org\n" );
    isnt( $status, 0, $case->[2] );
    like( $output, $case->[1], "$case->[2] diagnostic" );
    like(
        $output,
        qr/Expected expression after ORG/,
        "$case->[2] recovers on the next line"
    );
}

unlink_testfiles();
done_testing();
