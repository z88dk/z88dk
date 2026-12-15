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

for my $directive (qw(CALL_OZ CALL_PKG FPP INVOKE)) {
    my ( $status, $output ) =
        parse_source( "#define VALUE 42\nlabel: "
            . lc($directive)
            . " (VALUE+service)*2 : module after_call\n"
            . "$directive 0 \\ section after_separator\n" );
    is( $status, 0, "parse $directive" );
    like(
        $output,
        qr/Directive \Q$directive\E Exprs=\(42\+service\)\*2\n/,
        'retain the directive keyword and expression'
    );
    like(
        $output,
        qr/Directive MODULE Names=after_call\n/,
        'parse a statement after a colon'
    );
    like(
        $output,
        qr/Directive \Q$directive\E Exprs=0\n/,
        'accept a zero expression'
    );
    like(
        $output,
        qr/Directive SECTION Names=after_separator\n/,
        'parse a statement after a backslash'
    );

    for my $case (
        [
            '',
            qr/Expected an expression after \Q$directive\E/,
            'missing expression'
        ],
        [ ' (1+)',   qr/Unexpected/, 'invalid expression' ],
        [ ' "text"', qr/Unexpected/, 'string argument' ],
        [ ' 1,2', qr/Unexpected token ',' after statement/, 'extra argument' ],
        [ ' 1 2', qr/Unexpected token '2' after statement/, 'extra token' ],
        )
    {
        ( $status, $output ) = parse_source("$directive$case->[0]\norg\n");
        isnt( $status, 0, "$directive $case->[2]" );
        like( $output, $case->[1], "$case->[2] diagnostic" );
        like(
            $output,
            qr/Expected expression after ORG/,
            'recover on the next line'
        );
    }

    ( $status, $output ) = parse_source("module test : $directive : org\n");
    isnt( $status, 0, "$directive requires an expression before a separator" );
    like(
        $output,
        qr/Expected an expression after \Q$directive\E/,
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
