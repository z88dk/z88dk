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

my @cpus            = path('cpu.def')->slurp =~ /^X\(\d+, (\w+)\)/mg;
my @identifier_cpus = grep { /^[A-Za-z_]/ } @cpus;
my ( $status, $output ) =
    parse_source( join( '', map { "setcpu $_\n" } @identifier_cpus ) );
is( $status, 0, 'parse all CPU identifiers' );
my @parsed = $output =~ /Directive SETCPU CPU=(\w+)\n/g;
is_deeply( \@parsed, \@identifier_cpus, 'retain each CPU type in order' );

( $status, $output ) = parse_source(<<'ASM');
#define CPU_NAME z80n
label: SETCPU CPU_NAME : module after_cpu
setcpu vm1 \ section after_separator
ASM
is( $status, 0, 'parse SETCPU after a label and expand its identifier' );
like( $output, qr/Directive SETCPU CPU=z80n\n/,
    'retain the expanded CPU type' );
like(
    $output,
    qr/Directive MODULE Names=after_cpu\n/,
    'parse a statement after SETCPU'
);
like( $output, qr/Directive SETCPU CPU=vm1\n/, 'parse a second CPU type' );
like(
    $output,
    qr/Directive SECTION Names=after_separator\n/,
    'parse a statement after a backslash'
);

my $cpu_list = join( ', ', sort @cpus );
for my $name ( 'unknown_cpu', 'none' ) {
    ( $status, $output ) = parse_source("setcpu $name\norg\n");
    isnt( $status, 0, "reject $name" );
    like(
        $output,
        qr/error: Unsupported CPU \Q$name\E; use one of \Q$cpu_list\E\n/,
        'report the unsupported CPU and the complete supported list'
    );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover on the next line after an unsupported CPU'
    );
}

for my $case (
    [ '',       qr/Expected an identifier after SETCPU/, 'missing identifier' ],
    [ ' "z80"', qr/Expected an identifier after SETCPU/, 'string argument' ],
    [ ' 123',   qr/Expected an identifier after SETCPU/, 'integer argument' ],
    [ ' z80,vm1', qr/Unexpected token ',' after statement/, 'extra argument' ],
    [
        ' z80+1',
        qr/Unexpected token '\+' after statement/,
        'expression argument'
    ],
    )
{
    ( $status, $output ) = parse_source("setcpu$case->[0]\norg\n");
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
