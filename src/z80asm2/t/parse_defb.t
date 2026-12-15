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
defb 1,"hello",COUNT+2,"",(end-start),"a\n\"b"
db "first",2
defm 3,"middle",4
byte "last"
label: DB -1 : module after_bytes
defb 5 \ section next_section
ASM
is( $status, 0, 'parse DEFB and synonyms' );
like(
    $output,
    qr/Directive DEFB DefBytes=1,"hello",4\+2,"",\(end-start\),"a\\n\\"b"\n/,
    'retain mixed arguments and their order'
);
like(
    $output,
    qr/Directive DEFB DefBytes="first",2\n/,
    'parse DB with a string and an expression'
);
like(
    $output,
    qr/Directive DEFB DefBytes=3,"middle",4\n/,
    'parse DEFM with mixed arguments'
);
like(
    $output,
    qr/Directive DEFB DefBytes="last"\n/,
    'parse BYTE with a string'
);
like( $output, qr/Directive DEFB DefBytes=-1\n/, 'parse DB after a label' );
like(
    $output,
    qr/Directive MODULE Names=after_bytes\n/,
    'parse a statement after a colon'
);
like(
    $output,
    qr/Directive DEFB DefBytes=5\n/,
    'parse DEFB with one expression'
);
like(
    $output,
    qr/Directive SECTION Names=next_section\n/,
    'parse a statement after a backslash'
);

for my $case (
    [ "defb\n", qr/Expected an expression or string in DEFB/, 'missing list' ],
    [
        "db ,1\n", qr/Expected an expression or string in DEFB/,
        'leading comma'
    ],
    [
        "defm 1,\n",
        qr/Expected an expression or string in DEFB/,
        'trailing comma'
    ],
    [
        "byte 1,,2\n",
        qr/Expected an expression or string in DEFB/,
        'repeated comma'
    ],
    [ "defb 1,(2+)\n", qr/Unexpected/,       'invalid expression' ],
    [ "db 1 2\n",      qr/Unexpected token/, 'missing comma' ],
    [
        "byte \"a\" \"b\"\n",
        qr/Unexpected token/,
        'missing comma between strings'
    ],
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
