#!/usr/bin/perl
# =============================================================================
#  tests/client_epipe.pl — Client de test qui provoque EPIPE côté serveur
#  Responsable : Marwan — utilisé par tests/socle_reseau.sh (R10)
#
#  Usage : perl tests/client_epipe.pl <port> <nb_lignes> <attente_s>
#  1. tampon de réception minuscule (4 Kio) : le serveur se bloque vite dans
#     send() puisque ce client ne lit jamais ;
#  2. envoie nb_lignes lignes vides puis shutdown(SHUT_WR) : le FIN arrive
#     au serveur, qui passe en CLOSE_WAIT ;
#  3. attend, puis se termine avec des données non lues : le noyau envoie un
#     RST. Un RST reçu en CLOSE_WAIT fait échouer le send() bloqué avec
#     EPIPE, ce qui lèverait SIGPIPE sans la protection EX-09.
# =============================================================================
use strict;
use warnings;
use Socket;

my ($port, $n, $attente) = @ARGV;
die "usage: $0 <port> <nb_lignes> <attente_s>\n" unless defined $attente;
socket(my $s, PF_INET, SOCK_STREAM, 0) or die "socket: $!\n";
setsockopt($s, SOL_SOCKET, SO_RCVBUF, pack("i", 4096)) or die "SO_RCVBUF: $!\n";
connect($s, pack_sockaddr_in($port, inet_aton("127.0.0.1"))) or die "connect: $!\n";
my $donnees = "\n" x $n;
my $fait = 0;
while ($fait < length $donnees) {
    my $w = syswrite($s, $donnees, 65536, $fait);
    die "write: $!\n" unless defined $w;
    $fait += $w;
}
shutdown($s, 1) or die "shutdown: $!\n";
select(undef, undef, undef, $attente);
exit 0;
