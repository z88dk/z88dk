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
#define PAGE 42
label: mMu (slot+1),PAGE*2 : mmu 3,a \ mmu A,A+1
mmu 4,(a) : mmu 5,A : module after_mmu
section next_line
ASM
is( $status, 0, 'parse MMU forms' );
my @directives = $output =~ /Directive (MMU[^\n]*)/g;
is_deeply(
    \@directives,
    [
        'MMU Exprs=(slot+1),42*2',
        'MMU Exprs=3 Reg=A',
        'MMU Exprs=A,A+1',
        'MMU Exprs=4,(a)',
        'MMU Exprs=5 Reg=A',
    ],
    'retain expressions and distinguish the accumulator operand'
);
like(
    $output,
    qr/Directive MODULE Names=after_mmu\n/,
    'parse the following statement'
);
like(
    $output,
    qr/Directive SECTION Names=next_line\n/,
    'parse the following line'
);

for my $case (
    [ '',          qr/Expected an expression in MMU/ ],
    [ ' ,2',       qr/Expected an expression in MMU/ ],
    [ ' 1',        qr/Expected ',' in MMU/ ],
    [ ' 1 2',      qr/Expected ',' in MMU/ ],
    [ ' 1,',       qr/Expected an expression in MMU/ ],
    [ ' 1,,2',     qr/Expected an expression in MMU/ ],
    [ ' 1,2,3',    qr/Unexpected token/ ],
    [ ' 1,A,3',    qr/Unexpected token/ ],
    [ ' 1,(2+)',   qr/Unexpected/ ],
    [ ' 1,"text"', qr/Unexpected/ ],
    )
{
    ( $status, $output ) = parse_source("mmu$case->[0]\norg\n");
    isnt( $status, 0, "reject mmu$case->[0]" );
    like( $output, $case->[1], 'report invalid MMU syntax' );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover on the next line'
    );
}

for my $separator ( ':', '\\' ) {
    ( $status, $output ) = parse_source("mmu 1, $separator org\n");
    isnt( $status, 0, 'reject a missing expression before a separator' );
    like(
        $output,
        qr/Expected an expression in MMU/,
        'report the missing expression'
    );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover at the statement separator'
    );
}

unlink_testfiles();
done_testing();
