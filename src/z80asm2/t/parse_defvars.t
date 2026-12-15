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
#define COUNT 3
defvars $4000 {
    v1 ds.b 1
    v2 ds.b COUNT
    v3 ds.w 1
       ds.w 1
}
defvars 0 {
    prev ds.w 1
    next ds.w 1
    data ds.w 1
}
defvars -1 {
    v4 ds.p 1
    v5 ds.q 1
}
ASM
is( $status, 0, 'parse DEFVARS blocks' );
like(
    $output,
qr/Directive DEFVARS Exprs=16384 Defvars=v1:byte\*1,v2:byte\*3,v3:word\*1,word\*1\n/,
    'retain named and unnamed fields in order'
);
like(
    $output,
qr/Directive DEFVARS Exprs=0 Defvars=prev:word\*1,next:word\*1,data:word\*1\n/,
    'retain zero base and word fields'
);
like(
    $output,
    qr/Directive DEFVARS Exprs=-1 Defvars=v4:ptr\*1,v5:quad\*1\n/,
    'retain continuation base and all field widths'
);

( $status, $output ) = parse_source(<<'ASM');
defvars base+2

{
#if 0
    skipped ds.b 1
#endif
    ds
    DS DS.B (2+3)
    DS.W 0
    marker
} : module after_block
defvars 1 { name ds.p length+1 } : section after_inline
defvars 2 { }
#if marker
module leaked
#endif
ASM
is( $status, 0, 'parse expressions, labels, and inline blocks' );
like(
    $output,
qr/Directive DEFVARS Exprs=base\+2 Defvars=ds,DS:byte\*\(2\+3\),word\*0,marker\n/,
    'retain labels and count expressions'
);
like(
    $output,
    qr/Directive MODULE Names=after_block\n/,
    'parse statement after a closing brace'
);
like(
    $output,
    qr/Directive DEFVARS Exprs=1 Defvars=name:ptr\*length\+1\n/,
    'parse an inline field'
);
like(
    $output,
    qr/Directive SECTION Names=after_inline\n/,
    'parse statement after an inline block'
);
like( $output, qr/Directive DEFVARS Exprs=2\n/, 'parse an empty block' );
unlike( $output, qr/Defvars=.*skipped/, 'skip inactive conditional lines' );
unlike(
    $output,
    qr/Directive MODULE Names=leaked/,
    'fields do not create preprocessor definitions'
);

for my $case (
    [ "defvars\n",   qr/Expected an expression after DEFVARS/, 'missing base' ],
    [ "defvars 0\n", qr/Expected '\{' after DEFVARS/, 'missing opening brace' ],
    [
        "defvars 0 {\n name ds.b 1\n",
        qr/Expected '\}' to close DEFVARS/,
        'missing closing brace'
    ],
    [
        "defvars 0 { name ds.x 1 }\n",
        qr/Expected DS\.B, DS\.W, DS\.P or DS\.Q/,
        'invalid field width'
    ],
    [
        "defvars 0 { ds.w }\n",
        qr/Expected a count in DEFVARS/,
        'missing field count'
    ],
    [
        "defvars 0 { name ds.b 1 extra }\n",
        qr/Expected end of line or '\}'/,
        'unexpected field token'
    ],
    [
        "defvars 0 { name ds.b (1+) }\n",
        qr/Unexpected/,
        'invalid count expression'
    ],
    )
{
    ( $status, $output ) = parse_source( $case->[0] );
    isnt( $status, 0, $case->[2] );
    like( $output, $case->[1], "$case->[2] diagnostic" );
    unlike( $output, qr/Directive DEFVARS/,
        "$case->[2] does not emit a block" );
}

unlink_testfiles();
done_testing();
