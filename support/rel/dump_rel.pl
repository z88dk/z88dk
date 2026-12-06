#!/usr/bin/env perl

# Dump a .rel file to stdout in a human-readable format.

use Modern::Perl;
use Path::Tiny;

my $ABSOLUTE = 0;
my $PROGRAM_RELATIVE = 1;
my $DATA_RELATIVE = 2;
my $COMMON_RELATIVE = 3;

@ARGV==1 or die "Usage: $0 file.rel\n";

my $rel_file = $ARGV[0];
my @rel_data = map {ord} split //, path($rel_file)->slurp_raw;
my $cur_byte = -1;
my $cur_bit = 0;

# current location counter for each segment
my %location = (ABS=>0, PREL=>0, DREL=>0, CREL=>0);
my $cur_seg = 'PREL';

sub get_bit {
    if ($cur_bit < 1) {
        $cur_byte++;
        $cur_bit = 128;
    }
    die "reading beyond end of data" if $cur_byte >= @rel_data;
    my $bit = ($rel_data[$cur_byte] & $cur_bit) != 0 ? 1 : 0;
    $cur_bit >>= 1;
    return $bit;
}

sub get_boundary {
    while ($cur_bit >= 1) {
        get_bit();
    }
}

sub get_trailing() {
    while ($cur_byte+1 < @rel_data && $cur_bit >= 1) {
        get_bit();
    }
}

sub get_bits {
    my($size) = @_;
    my $value = 0;
    my $count = 0;
    for (1..$size) {
        $value = ($value << 1) | get_bit();
    }
    if ($size == 16) {
        $value = (($value >> 8) & 0xff) | (($value << 8) & 0xff00);
    }
    return $value;
}

sub get_name {
    my $size = get_bits(3);
    my $name = "";
    for (1..$size) {
        my $byte = get_bits(8);
        $name .= chr($byte);
    }
    return $name;
}

sub get_address {
    my $type = get_bits(2);
    my $type_str = ("ABS", "PREL", "DREL", "CREL")[$type];
    my $address = get_bits(16);
    return ($type_str, $address);
}

sub get_item {
    if (get_bits(1) == 0) {
        # data byte
        my $byte = get_bits(8);
        say sprintf "byte 0x%04x 0x%02x '%c'",
            $location{$cur_seg}, $byte, $byte>=32 && $byte<=126 ? $byte : ord('.');
        $location{$cur_seg}++;
    }
    else {
        my $type = get_bits(2);
        if ($type == 0) {
            my $item = get_bits(4);
            if ($item == 0) {
                # entry symbol
                my $name = get_name();
                say "entry_symbol '$name'";
            }
            elsif ($item == 1) {
                # select common block
                my $name = get_name();
                say "select_common_block '$name'";
            }
            elsif ($item == 2) {
                # program name
                my $name = get_name();
                say "program_name '$name'";
            }
            elsif ($item == 3) {
                # unused
                die "Unused bits encountered";
            }
            elsif ($item == 4) {
                # unused
                die "Unused bits encountered";
            }
            elsif ($item == 5) {
                # define common size
                my($type, $address) = get_address();
                my $name = get_name();
                say "define_common_size $type ".
                    sprintf("0x%04x", $address).
                    " '$name'";
            }
            elsif ($item == 6) {
                # chain external
                my($type, $address) = get_address();
                my $name = get_name();
                say "chain_external $type ".
                    sprintf( "0x%04x", $address ).
                    " '$name'";
            }
            elsif ($item == 7) {
                # entry point
                my($a, $b, $c) = ($1, $2, $3);
                my($type, $address) = get_address();
                my $name = get_name();
                say "entry_point $type ".
                    sprintf( "0x%04x", $address ).
                    " '$name'";
            }
            elsif ($item == 8) {
                # unused
                die "Unused bits encountered";
            }
            elsif ($item == 9) {
                # external plus offset
                my($type, $address) = get_address();
                say "external_plus_offset $type ".
                    sprintf( "0x%04x", $address );
            }
            elsif ($item == 10) {
                # define data size
                my($type, $address) = get_address();
                say "define_data_size $type ".
                    sprintf( "0x%04x", $address );
            }
            elsif ($item == 11) {
                # set location counter
                my($type, $address) = get_address();
                say "set_location_counter $type ".
                    sprintf( "0x%04x", $address );
                $cur_seg = $type;
                $location{$cur_seg} = $address;
            }
            elsif ($item == 12) {
                # chain address
                my($type, $address) = get_address();
                say "chain_address $type ".
                    sprintf( "0x%04x", $address );
            }
            elsif ($item == 13) {
                # define program size
                my($type, $address) = get_address();
                say "define_program_size $type ".
                    sprintf( "0x%04x", $address );
            }
            elsif ($item == 14) {
                # end module
                my($type, $address) = get_address();
                get_boundary();
                say "end_module $type ".
                    sprintf( "0x%04x", $address );
            }
            else { # ($item == 15)
                # end file
                say "end_file";
                return 0;
            }
        }
        else {
            my $type_str = ("program_relative", 
                            "data_relative", 
                            "common_relative")[$type-1];
            my $address = get_bits(16);
            say "$type_str ",sprintf("0x%04x", $address);
            $location{$cur_seg} += 2;
        }
    }
    return 1;
}

while (get_item()) {
}
get_trailing();
