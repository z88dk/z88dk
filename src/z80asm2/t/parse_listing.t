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
label: LsToN : lStOfF \ lston ; comment
lstoff
lston
module after_listing
section next_line
ASM
is( $status, 0, 'parse listing directives' );
my @directives = $output =~ /Directive (LST[^\n]*)/g;
is_deeply(
    \@directives,
    [ 'LSTON', 'LSTOFF', 'LSTON', 'LSTOFF', 'LSTON' ],
    'retain listing directives in order without arguments'
);
like(
    $output,
    qr/Directive MODULE Names=after_listing\n/,
    'parse the following statement'
);
like(
    $output,
    qr/Directive SECTION Names=next_line\n/,
    'parse the following line'
);

for my $name (qw(LSTON LSTOFF)) {
    for my $arg ( '1', 'symbol', ',1' ) {
        ( $status, $output ) = parse_source("$name $arg : org\n");
        isnt( $status, 0, "reject $name with $arg" );
        like( $output, qr/Unexpected token/, 'report the unexpected argument' );
        unlike(
            $output,
            qr/Directive \Q$name\E\n/,
            'discard the invalid directive'
        );
        like(
            $output,
            qr/Expected expression after ORG/,
            'recover at the statement separator'
        );
    }
    ( $status, $output ) = parse_source("$name 1\norg\n");
    isnt( $status, 0, "reject $name with an argument before a new line" );
    like(
        $output,
        qr/Expected expression after ORG/,
        'recover on the next line'
    );
}

unlink_testfiles();
done_testing();
