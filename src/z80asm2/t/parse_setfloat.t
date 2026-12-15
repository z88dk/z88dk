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

my @types = path('float.def')->slurp =~ /^X\((\w+)\)/mg;
my ( $status, $output ) =
    parse_source( join( '', map { "setfloat $_\n" } @types ) );
is( $status, 0, 'parse all float types' );
my @parsed = $output =~ /Directive SETFLOAT Float=(\w+)\n/g;
is_deeply( \@parsed, \@types, 'retain each float type in order' );

( $status, $output ) = parse_source(<<'ASM');
#define FLOAT_NAME ieee32
label: SETFLOAT FLOAT_NAME : module after_float
setfloat math48 \ section after_separator
ASM
is( $status, 0, 'parse SETFLOAT after a label and expand its identifier' );
like(
    $output,
    qr/Directive SETFLOAT Float=ieee32\n/,
    'retain the expanded float type'
);
like(
    $output,
    qr/Directive MODULE Names=after_float\n/,
    'parse a statement after SETFLOAT'
);
like(
    $output,
    qr/Directive SETFLOAT Float=math48\n/,
    'parse a second float type'
);
like(
    $output,
    qr/Directive SECTION Names=after_separator\n/,
    'parse a statement after a backslash'
);

my $type_list = join( ', ', sort @types );
for my $name ( 'unknown_float', 'none' ) {
    ( $status, $output ) = parse_source("setfloat $name\norg\n");
    isnt( $status, 0, "reject $name" );
    like(
        $output,
qr/error: Unsupported float type \Q$name\E; use one of \Q$type_list\E\n/,
        'report the unsupported float type and the complete supported list'
    );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover on the next line after an unsupported float type'
    );
}

for my $case (
    [ '', qr/Expected an identifier after SETFLOAT/, 'missing identifier' ],
    [
        ' "ieee32"',
        qr/Expected an identifier after SETFLOAT/,
        'string argument'
    ],
    [ ' 32', qr/Expected an identifier after SETFLOAT/, 'integer argument' ],
    [
        ' ieee32,math48',
        qr/Unexpected token ',' after statement/,
        'extra argument'
    ],
    [
        ' ieee32+1',
        qr/Unexpected token '\+' after statement/,
        'expression argument'
    ],
    )
{
    ( $status, $output ) = parse_source("setfloat$case->[0]\norg\n");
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
