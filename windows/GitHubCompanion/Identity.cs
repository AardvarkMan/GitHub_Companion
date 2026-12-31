using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;

namespace GitHubCompanion;

internal sealed class Identity : IDisposable
{
    private const string Subject = "CN=GitHub Companion Local";
    private readonly string tokenPath = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "GitHubCompanion", "device-token.bin");

    public X509Certificate2 Certificate { get; }
    public string Token { get; }

    public Identity()
    {
        using var store = new X509Store(StoreName.My, StoreLocation.CurrentUser);
        store.Open(OpenFlags.ReadWrite);
        Certificate = store.Certificates
            .OfType<X509Certificate2>()
            .FirstOrDefault(c => c.Subject == Subject && c.HasPrivateKey &&
                c.NotAfter.ToUniversalTime() > DateTime.UtcNow.AddDays(1))
            ?? CreateCertificate(store);
        Directory.CreateDirectory(Path.GetDirectoryName(tokenPath)!);
        if (File.Exists(tokenPath))
        {
            Token = System.Text.Encoding.UTF8.GetString(ProtectedData.Unprotect(
                File.ReadAllBytes(tokenPath), null, DataProtectionScope.CurrentUser));
        }
        else
        {
            Token = Convert.ToHexString(RandomNumberGenerator.GetBytes(32));
            File.WriteAllBytes(tokenPath, ProtectedData.Protect(
                System.Text.Encoding.UTF8.GetBytes(Token), null, DataProtectionScope.CurrentUser));
        }
    }

    private static X509Certificate2 CreateCertificate(X509Store store)
    {
        using RSA rsa = RSA.Create(2048);
        var request = new CertificateRequest(Subject, rsa, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, false, 0, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(
            X509KeyUsageFlags.DigitalSignature | X509KeyUsageFlags.KeyEncipherment | X509KeyUsageFlags.KeyCertSign, true));
        var names = new SubjectAlternativeNameBuilder();
        names.AddDnsName("github-companion.local");
        request.CertificateExtensions.Add(names.Build());
        using var generated = request.CreateSelfSigned(DateTimeOffset.UtcNow.AddDays(-1), DateTimeOffset.UtcNow.AddYears(3));
        var persisted = X509CertificateLoader.LoadPkcs12(generated.Export(X509ContentType.Pfx), null,
            X509KeyStorageFlags.UserKeySet | X509KeyStorageFlags.PersistKeySet);
        store.Add(persisted);
        return persisted;
    }

    public void Dispose() => Certificate.Dispose();
}
