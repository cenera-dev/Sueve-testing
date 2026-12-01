#!/usr/bin/perl
# Claude Code runs this before each Bash and PowerShell call. It refuses the
# commands that switch off the hooks of the gate. Exit code 2 blocks the call.
#
# It stops a mistake and not an intention: it does not look into scripts.

use strict;
use warnings;

my $input = do { local $/; <STDIN> };
exit 0 unless defined $input && $input =~ /git|\.claude|sueve_/i;

# A clone without the installed hooks has nothing to protect.
my $project = $ENV{CLAUDE_PROJECT_DIR} // '.';
exit 0 if -d "$project/.git" && !-e "$project/.git/hooks/sueve_gate_rules.sh";

require JSON::PP;
my $call = JSON::PP::decode_json($input);
my $is_powershell = $call->{tool_name} eq 'PowerShell';

my %PREFIX = map { $_ => 1 } qw(if then else elif do while until ! export);
my %WRAPPER = map { $_ => 1 } qw(env command exec time nohup xargs sudo timeout nice);
my %SHELL = map { $_ => 1 } qw(sh bash eval powershell pwsh cmd iex invoke-expression);
my %READER = map { $_ => 1 } qw(echo printf cat grep egrep rg awk head tail wc find ls diff);
my %WRITER = map { $_ => 1 } qw(rm mv ln chmod touch truncate tee unlink rmdir del erase rd ren
  remove-item ri move-item mi rename-item rni new-item ni set-content sc add-content ac
  out-file clear-content clc);
my %COPIER = map { $_ => 1 } qw(cp copy install copy-item cpi);
my %GIT_VALUE = map { $_ => 1 } qw(-C --git-dir --work-tree --namespace --exec-path);

check_text($call->{tool_input}{command});
exit 0;

# Perl ends with 255 after an error, and that code alone does not block a call.
BEGIN { $SIG{__DIE__} = sub { print STDERR "sueve guard: error: $_[0]"; exit 2 if defined $^S && !$^S } }

sub block {
  print STDERR "sueve guard: this call $_[0]. Only the user does this. Do not try another form: report it.\n";
  exit 2;
}

# The text of a here-document is data.
sub without_here_documents {
  my ($text) = @_;
  $text =~ s/\r//g;
  return $text =~ s/@(['"])\n.*?\n\1@/''/gsr if $is_powershell;
  return $text =~ s/(?<!<)<<(?!<)-?\s*(['"\\]?)(\w+)\1?([^\n]*)\n(?:.*?\n)??\s*\2(?=\n|\)|$)/$3/gsr;
}

# Simple commands as lists of words, without the quotes. A redirection is the
# word '>' and then its file.
sub simple_commands {
  my ($text) = @_;
  my $escape = $is_powershell ? qr/`/ : qr/\\/;
  my $inner = qr/(?<inner>\((?:[^()'"\\]++|\\.|'[^']*'|"[^"]*"|(?&inner))*+\))/s;
  my $in_quotes = $is_powershell ? qr/[^"`\$]++|`.|""|\$$inner?/s : qr/[^"\\`\$]++|\\.|`[^`]*`|`|\$$inner?/s;
  my (@commands, @words, $word);
  my $add_quoted = sub {
    my ($quoted) = @_;
    $word = ($word // '') . $quoted;
    my @inner;
    push @inner, $+{inner} // $+{rest} while $quoted =~ /(?<!$escape)\$(?:$inner|(?<rest>\(.*))/gs;
    push @inner, $quoted =~ /(?<!\\)`([^`]*)`/g unless $is_powershell;
    check_text($_) for @inner;
  };
  my $end_word = sub { push @words, $word if defined $word; undef $word };
  for ($text) {
    while (!/\G\z/gc) {
      if (/\G$escape\n/gc) { }
      elsif (/\G$escape(.)/gcs || /\G'([^']*)'/gc) { $word = ($word // '') . $1 }
      elsif (/\G"((?:$in_quotes)*+)"/gc) { $add_quoted->($1) }
      elsif (/\G(?<![^\s;&|(])#[^\n]*/gc) { }
      elsif (/\G\d?&?>[>|]?(?!&)/gc) { $end_word->(); push @words, '>' }
      elsif (/\G\d?>&\d?/gc) { $end_word->() }
      elsif (/\G(?:[\n;|&(){}]|`)/gc) { $end_word->(); push @commands, [@words]; @words = () }
      elsif (/\G[ \t]+/gc) { $end_word->() }
      elsif (/\G(.)/gcs) { $word = ($word // '') . $1 }
    }
  }
  $end_word->();
  return grep { @$_ } @commands, [@words];
}

sub check_text {
  my ($text) = @_;
  check_command(@$_) for simple_commands(without_here_documents($text));
}

sub check_assignment {
  block('sets a variable of the gate or of the git configuration')
    if $_[0] =~ /^(?:\$env:)?(?:GIT_CONFIG(?:_\w+)?|SUEVE_USER_ACCEPTS)(?:=|$)/i;
}

sub is_protected {
  my $path = lc($_[0] =~ s{\\}{/}gr);
  return $path =~ m{(^|/)\.git/(.*/)?(hooks|refs|packed-refs|config|config\.worktree|sueve-gate[^/]*)(/|$)}
    || $path =~ m{(^|/)\.git/?$}
    || $path =~ m{(^|/)\.claude(/?|/settings(\.local)?\.json)$};
}

sub check_write {
  block("writes to $_") for grep { is_protected($_) } @_;
}

sub program { lc($_[0] =~ s{.*[/\\]}{}sr) =~ s/\.exe$//r }

sub check_command {
  my @words = @_;
  for my $index (0 .. $#words - 1) {
    check_write($words[$index + 1]) if $words[$index] eq '>';
  }
  my $name = '';
  while (@words) {
    my $word = shift @words;
    check_assignment($word);
    if ($is_powershell && $word =~ s/^\$[\w:]+(=|$)//) {
      shift @words if @words && $words[0] =~ /^\+?=$/;
      unshift @words, $word if $word ne '';
      next;
    }
    $name = program($word);
    last unless $PREFIX{$name} || $word =~ /^\w+=/ || $word =~ /^-/;
  }
  return check_each_start($name, @words) if $WRAPPER{$name} || $SHELL{$name};
  return check_git(@words) if $name eq 'git';
  block('installs or removes the hooks')
    if $name eq 'sueve_hooks.sh' && grep { /^(un)?install$/ } @words;
  check_write(@words) if $WRITER{$name} || ($name =~ /^(sed|perl)$/ && grep { /^-\w*i/ } @words);
  check_copy(@words) if $COPIER{$name} && @words > 1;
  check_write(map { /^of=(.*)/ } @words) if $name eq 'dd';
}

sub check_copy {
  my $target = pop(@_) =~ s{[/\\]+$}{}r;
  return check_write($target) unless $target =~ /\.claude$/;
  check_write(map { "$target/" . s{.*[/\\]}{}sr } @_);
}

# The options of these programs differ too much to know which word is the
# command, so each word can be its start, or a complete script.
sub check_each_start {
  my ($wrapper, @words) = @_;
  for my $index (0 .. $#words) {
    my $word = $words[$index];
    last if $READER{program($word)};
    check_text($word) if $SHELL{$wrapper} && $word =~ /\s/;
    check_command(@words[$index .. $#words]) if $word !~ /^-/;
    last if program($word) eq 'git';
  }
}

sub check_git {
  my @words = @_;
  while (@words && $words[0] =~ /^-/) {
    my $option = shift @words;
    my $value = $option =~ /^(-c|--config-env)$/ ? shift @words // '' : $option;
    block('changes the folder of the hooks') if $value =~ /core\.hookspath/i;
    block('makes an alias that skips the hooks') if $value =~ /alias\..*--no-veri/i;
    shift @words if $GIT_VALUE{$option};
  }
  my $command = shift @words // '';
  check_commit(@words) if $command eq 'commit';
  check_config(@words) if $command eq 'config';
  block('skips the hooks') if $command eq 'merge' && grep { /^--no-veri(f|fy)?$/ } options(@words);
  block('makes main another name of a branch')
    if $command eq 'symbolic-ref' && "@words" =~ m{^(?:-\S+ )*refs/heads/main\b}i;
}

sub options {
  my @options;
  while (@_ && $_[0] ne '--') {
    my $word = shift;
    push @options, $word if $word =~ /^-/;
    shift if $word =~ /^(-[^-mFCctSu]*[mFCct]|--(message|file|author|date|trailer|template|fixup|squash))$/;
  }
  return @options;
}

sub check_commit {
  for my $option (options(@_)) {
    block('skips the hooks') if $option =~ /^--no-veri/ || $option =~ /^-[^-mFCctSu]*n/;
  }
}

sub check_config {
  my @words = @_;
  return unless "@words" =~ /hookspath|alias\..*--no-veri/i;
  my @names = grep { !/^-/ } @words;
  shift @names if @names && $names[0] =~ /^(get|set|unset|list)$/;
  block('changes the folder of the hooks or makes an alias that skips them')
    if @names > 1 || grep { /^(--unset|--add|--replace-all|unset|set)/ } @words;
}
