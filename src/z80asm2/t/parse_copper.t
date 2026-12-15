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
#define VALUE 42
label: cu.wait (line+1),VALUE : cu.move register,2*3
Cu.Stop \ CU.NOP : module after_copper
section next_line
ASM
is( $status, 0, 'parse all copper directives' );
my @directives = $output =~ /Directive (CU\.[^\n]+)/g;
is_deeply(
    \@directives,
    [
        'CU.WAIT Exprs=(line+1),42', 'CU.MOVE Exprs=register,2*3',
        'CU.STOP',                   'CU.NOP'
    ],
    'retain copper names and ordered expressions'
);
like(
    $output,
    qr/Directive MODULE Names=after_copper\n/,
    'parse a statement after copper directives'
);
like( $output, qr/Directive SECTION Names=next_line\n/, 'parse the next line' );

for my $name (qw(WAIT MOVE)) {
    for my $case (
        [
            '',
            qr/Expected an expression in CU\.\Q$name\E/,
            'missing expressions'
        ],
        [
            ' ,2',
            qr/Expected an expression in CU\.\Q$name\E/,
            'missing first expression'
        ],
        [ ' 1', qr/Expected ',' in CU\.\Q$name\E/, 'missing comma' ],
        [
            ' 1,',
            qr/Expected an expression in CU\.\Q$name\E/,
            'missing second expression'
        ],
        [
            ' 1,,2',
            qr/Expected an expression in CU\.\Q$name\E/,
            'repeated comma'
        ],
        [ ' 1,2,3',    qr/Unexpected token/, 'extra expression' ],
        [ ' 1,(2+)',   qr/Unexpected/,       'invalid expression' ],
        [ ' 1,"text"', qr/Unexpected/,       'string argument' ],
        )
    {
        ( $status, $output ) = parse_source("cu.$name$case->[0]\norg\n");
        isnt( $status, 0, "$name $case->[2]" );
        like( $output, $case->[1], 'report the syntax error' );
        like(
            $output,
            qr/Expected expression after ORG/,
            'recover on the next line'
        );
    }
}

for my $source ( 'cu.stop 1', 'cu.nop 1,2', 'cu.unknown', 'cu', 'cu.', 'cu.1' )
{
    ( $status, $output ) = parse_source("$source\norg\n");
    isnt( $status, 0, "reject $source" );
    like(
        $output,
        qr/error: (?:Unexpected token|Expected CU\.WAIT)/,
        'report invalid copper syntax'
    );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover on the next line'
    );
}

( $status, $output ) = parse_source("cu.wait 1, : org\n");
isnt( $status, 0, 'reject a missing expression before a separator' );
like(
    $output,
    qr/Expected an expression in CU\.WAIT/,
    'report the missing expression'
);
like(
    $output,
    qr/Expected expression after ORG/,
    'recover at the statement separator'
);

unlink_testfiles();
done_testing();
