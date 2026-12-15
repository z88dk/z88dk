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
#define VALUE 7
defgroup

{
    sym_zero
    sym_ten = 2*5, sym_eleven,
#if 0
    skipped
#endif
    sym_twelve
    named = VALUE
} : module after_block
defgroup { first=1, second=(2+3), }
section after_groups
ASM
is( $status, 0, 'parse multiline and inline groups' );
like(
    $output,
qr/Directive DEFGROUP Defgroup=sym_zero,sym_ten=2\*5,sym_eleven,sym_twelve,named=7\n/,
    'retain names and expressions in order'
);
like(
    $output,
    qr/Directive MODULE Names=after_block\n/,
    'parse statement after closing brace'
);
like(
    $output,
    qr/Directive DEFGROUP Defgroup=first=1,second=\(2\+3\)\n/,
    'parse inline group and trailing comma'
);
like(
    $output,
    qr/Directive SECTION Names=after_groups\n/,
    'parse line after group'
);
unlike( $output, qr/Defgroup=.*skipped/, 'skip inactive conditional lines' );

( $status, $output ) = parse_source(
    "defgroup {\n first = 1\n}\n#if first\nmodule leaked\n#endif\n");
is( $status, 0, 'parse group without defining preprocessor constants' );
unlike(
    $output,
    qr/Directive MODULE Names=leaked/,
    'group assignments do not create preprocessor definitions'
);

for my $case (
    [ "defgroup\n", qr/Expected '\{' after DEFGROUP/, 'missing opening brace' ],
    [
        "defgroup {\n name\n",
        qr/Expected '\}' to close DEFGROUP/,
        'missing closing brace'
    ],
    [
        "defgroup { name = }\n",
        qr/Expected an expression in DEFGROUP/,
        'missing expression'
    ],
    [
        "defgroup { name other }\n",
        qr/Expected ',' or '\}' in DEFGROUP/,
        'missing comma'
    ],
    [
        "defgroup { name,, other }\n",
        qr/Expected an identifier in DEFGROUP/,
        'repeated comma'
    ],
    )
{
    ( $status, $output ) = parse_source( $case->[0] );
    isnt( $status, 0, $case->[2] );
    like( $output, $case->[1], "$case->[2] diagnostic" );
}

unlink_testfiles();
done_testing();
