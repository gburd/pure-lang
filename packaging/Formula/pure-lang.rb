class PureLang < Formula
  desc "Functional programming language based on term rewriting"
  homepage "https://github.com/gburd/pure-lang"
  url "https://github.com/gburd/pure-lang/releases/download/pure-0.68.1/pure-0.68.1.tar.gz"
  # The release workflow fills this in.
  sha256 "0000000000000000000000000000000000000000000000000000000000000000"
  license all_of: ["GPL-3.0-or-later", "LGPL-3.0-or-later", "BSD-3-Clause"]

  depends_on "gmp"
  depends_on "llvm"
  depends_on "mpfr"
  depends_on "readline"

  def install
    system "./configure", "--prefix=#{prefix}", "--enable-release",
           "--without-elisp", "--without-texmacs",
           "--with-tool-prefix=#{Formula["llvm"].opt_bin}"
    system "make"
    system "make", "install"
  end

  test do
    assert_equal "55\n", pipe_output("#{bin}/pure -q", "foldl (+) 0 (1..10);\n")
  end
end
