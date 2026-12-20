#!/usr/bin/env perl

use Modern::Perl;
use Data::Dump 'dump';

my %prefixes;
my %suffixes;
my %opcodes;
my %flags;
my %operands;

@ARGV = 'dev/cpu/opcodes.dat';
while (<>) {
    chomp;
    s/\|.*//;

    # collect prefixes
    for my $pfx (qw( altd alts altsd ioi ioe mb )) {
        s/^$pfx\b// and $prefixes{$pfx}++;
        s/^\s+//;
    }

    # collect suffixes
    s/(\.([ls](i[ls])?|i[ls]))// and $suffixes{$1}++;

    # collect flags
    for my $flag (
        qw( nz z nc c po pe p m
        eq ne gtu geu ltu leu ge gt le lt
        v nv
        lo lz
        nk k nx5 x5 of )
        )
    {
        s/^(call|call3|jp|jp3|jr|jre|jmp|lljp|flag|rst) $flag, /$1 /
            and $flags{$flag}++;
        s/^(ret|ret3) $flag$/$1/ and $flags{$flag}++;
    }

    # separate opcode and operands
    if (/ /) {
        my ( $opcode, $args ) = split ' ', $_, 2;
        $opcodes{$opcode}++;
        my @args = split /\s*,\s*/, $args;
        for (@args) {
            $operands{$_}++;
        }
    }
    else {
        $opcodes{$_}++;
    }
}

say "Prefixes:";
say dump \%prefixes;

say "Suffixes:";
say dump \%suffixes;

say "Opcodes:";
say dump \%opcodes;

say "Flags:";
say dump \%flags;

say "Operands:";
say dump \%operands;
