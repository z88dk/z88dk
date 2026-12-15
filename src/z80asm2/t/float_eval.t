#!/usr/bin/env perl

BEGIN { use lib 't'; require 'testlib.pl'; }

use Modern::Perl;

my $exe = 'float_eval' . $Config{_exe};
run_ok("make build/$exe");
my $driver = File::Spec->catfile( 'build', $exe );

sub evaluate {
    my (@args) = @_;
    my $output = capture_merged { system( $driver, @args ); };
    my $status = $?;
    $output =~ s/\r\n/\n/g;
    return ( $status, $output );
}

for my $case (
    [ '2+3*4',                    14 ],
    [ '(2+3)*4',                  20 ],
    [ '8-3-2',                    3 ],
    [ '16/4/2',                   2 ],
    [ '2**3**2',                  512 ],
    [ '-2**2',                    4 ],
    [ '2**-2',                    0.25 ],
    [ '+-+-2.5',                  2.5 ],
    [ '1+2.5/2',                  2.25 ],
    [ 'PI',                       3.141592653589793 ],
    [ 'E',                        2.718281828459045 ],
    [ 'acos(1)',                  0 ],
    [ 'acosh(1)',                 0 ],
    [ 'asin(0)',                  0 ],
    [ 'asinh(0)',                 0 ],
    [ 'atan(0)',                  0 ],
    [ 'atanh(0)',                 0 ],
    [ 'cbrt(27)',                 3 ],
    [ 'ceil(1.2)',                2 ],
    [ 'cos(0)',                   1 ],
    [ 'cosh(0)',                  1 ],
    [ 'erf(0)',                   0 ],
    [ 'erfc(0)',                  1 ],
    [ 'exp(0)',                   1 ],
    [ 'exp2(3)',                  8 ],
    [ 'expm1(0)',                 0 ],
    [ 'fabs(-3)',                 3 ],
    [ 'floor(-1.2)',              -2 ],
    [ 'lgamma(1)',                 0 ],
    [ 'log(E)',                    1 ],
    [ 'log10(100)',                2 ],
    [ 'log1p(0)',                  0 ],
    [ 'log2(8)',                   3 ],
    [ 'logb(8)',                   3 ],
    [ 'nearbyint(1.2)',            1 ],
    [ 'rint(1.2)',                 1 ],
    [ 'round(1.6)',                2 ],
    [ 'sin(PI/2)',                 1 ],
    [ 'sinh(0)',                   0 ],
    [ 'sqrt(9)',                   3 ],
    [ 'tan(0)',                    0 ],
    [ 'tanh(0)',                   0 ],
    [ 'tgamma(5)',                 24 ],
    [ 'trunc(-1.8)',              -1 ],
    [ 'atan2(0,-1)',              3.141592653589793 ],
    [ 'copysign(2,-1)',           -2 ],
    [ 'fdim(5,2)',                 3 ],
    [ 'fmax(-2,3)',                3 ],
    [ 'fmin(-2,3)',               -2 ],
    [ 'fmod(5.5,2)',               1.5 ],
    [ 'hypot(3,4)',                5 ],
    [ 'nextafter(1,1)',            1 ],
    [ 'pow(2,3)',                  8 ],
    [ 'remainder(5,2)',            1 ],
    [ 'fma(2,3,4)',                10 ],
    [ 'SQRT(pow(2,4))+sin(pi/2)',  5 ],
    )
{
    my ( $status, $output ) = evaluate( $case->[0] );
    is( $status, 0, "$case->[0] succeeds with stale errno" );
    my ($value) = $output =~ /^Value=([^\n]+)/m;
    ok(
        defined($value)
            && abs( $value - $case->[1] ) <= 1e-12 * ( 1 + abs( $case->[1] ) ),
        "$case->[0] evaluates to $case->[1]"
    ) or diag $output;
    like( $output, qr/^Errors=0$/m, 'no error was reported' );
}

for my $case (
    [ '1+2,4',        ',' ],
    [ '2*3)',         ')' ],
    [ '7 : module',   ':' ],
    [ '8 \\ section', '\\' ],
    [ '9 unused',     'Identifier' ],
    )
{
    my ( $status, $output ) = evaluate( $case->[0] );
    is( $status, 0, "$case->[0] parses a prefix" );
    like(
        $output,
        qr/^Remaining=\Q$case->[1]\E$/m,
        'leave the first unused token'
    );
}

for my $case (
    [ '1/0',         qr/Division by zero/ ],
    [ '1/(-0.0)',    qr/Division by zero/ ],
    [ 'sqrt(-1)',    qr/Floating-point/ ],
    [ 'log(0)',      qr/Floating-point/ ],
    [ 'exp(10000)',  qr/Floating-point/ ],
    [ '(-1)**0.5',   qr/Floating-point/ ],
    [ '1e308*1e308', qr/Floating-point/ ],
    [ 'fmod(1,0)',   qr/Floating-point/ ],
    [ 'sqrt()',      qr/Expected a floating-point expression/ ],
    [ 'sqrt(1,2)',   qr/Expected '\)'/ ],
    [ 'pow(2)',      qr/Expected ','/ ],
    [ 'pow(2,)',     qr/Expected a floating-point expression/ ],
    [ 'fma(1,2)',    qr/Expected ','/ ],
    [ 'sqrt 1',      qr/Expected '\('/ ],
    [ '(1+2',        qr/Expected '\)'/ ],
    [ '1+',          qr/Expected a floating-point expression/ ],
    [ 'unknown',     qr/Expected a floating-point expression/ ],
    [ '"text"',      qr/Expected a floating-point expression/ ],
    )
{
    my ( $status, $output ) = evaluate( $case->[0] );
    isnt( $status, 0, "$case->[0] fails" );
    like( $output, $case->[1],      'report the evaluation or syntax error' );
    like( $output, qr/^Errors=1$/m, 'report exactly one error' );
}

my ( $status, $output ) = evaluate();
isnt( $status, 0, 'reject a NULL token stream' );
like(
    $output,
    qr/Expected a floating-point expression/,
    'report the missing expression'
);
like( $output, qr/^Remaining=NULL$/m, 'leave a NULL cursor unchanged' );

done_testing();
