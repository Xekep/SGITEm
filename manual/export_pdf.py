import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    manual_dir = Path(__file__).resolve().parent
    source = manual_dir / "Руководство.docx"
    parser = argparse.ArgumentParser(description="Export the SGITEm manual with LibreOffice Writer")
    parser.add_argument("output", nargs="?", type=Path, default=manual_dir / ".state" / "manual.pdf")
    parser.add_argument("--soffice", help="Path to LibreOffice's soffice executable")
    args = parser.parse_args()

    soffice = args.soffice or shutil.which("soffice.com" if os.name == "nt" else "soffice")
    if not soffice and os.name == "nt":
        default_soffice = Path(os.environ["ProgramFiles"]) / "LibreOffice" / "program" / "soffice.com"
        if default_soffice.is_file():
            soffice = default_soffice
    if not soffice:
        parser.error("LibreOffice Writer was not found. Install it or set --soffice.")
    if not source.is_file():
        parser.error(f"Manual source not found: {source}")

    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".manual-", dir=output.parent) as temporary:
        scratch = Path(temporary)
        profile = (scratch / "profile").as_uri()
        subprocess.run([
            soffice, f"-env:UserInstallation={profile}", "--headless", "--convert-to", "pdf:writer_pdf_Export",
            "--outdir", scratch, source,
        ], check=True)

        generated = scratch / source.with_suffix(".pdf").name
        if not generated.is_file():
            parser.error(f"LibreOffice did not produce a PDF from {source.name}")
        with generated.open("rb") as pdf:
            if pdf.read(5) != b"%PDF-":
                parser.error(f"LibreOffice produced an invalid PDF from {source.name}")
        generated.replace(output)
    print(f"Exported {output}")


if __name__ == "__main__":
    main()
