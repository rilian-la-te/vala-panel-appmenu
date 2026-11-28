[CCode(cheader_filename="config.h")]
namespace Config {
   [CCode (cname = "GETTEXT_PACKAGE")]
   public const string GETTEXT_PACKAGE;
   [CCode (cname = "LOCALE_DIR")]
   public const string LOCALE_DIR;
}
