namespace GitHubCompanion;

internal enum CompanionCharacter { Cat, Raccoon, Labrador, Bunny }

internal sealed class CharacterPreference(string path)
{
    public static string DefaultPath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "GitHubCompanion", "character.txt");

    public CompanionCharacter Load()
    {
        string value;
        try { value = File.ReadAllText(path).Trim(); }
        catch (FileNotFoundException) { return CompanionCharacter.Cat; }
        catch (DirectoryNotFoundException) { return CompanionCharacter.Cat; }
        return value switch
        {
            "cat" => CompanionCharacter.Cat,
            "raccoon" => CompanionCharacter.Raccoon,
            "labrador" => CompanionCharacter.Labrador,
            "bunny" => CompanionCharacter.Bunny,
            _ => throw new InvalidDataException("The saved character is not recognized."),
        };
    }

    public void Save(CompanionCharacter character)
    {
        string value = WireName(character);
        string directory = Path.GetDirectoryName(Path.GetFullPath(path))!;
        Directory.CreateDirectory(directory);
        string temporary = Path.Combine(directory, $".character-{Guid.NewGuid():N}.tmp");
        try
        {
            File.WriteAllText(temporary, value);
            File.Move(temporary, path, true);
        }
        finally
        {
            if (File.Exists(temporary)) File.Delete(temporary);
        }
    }

    public static string WireName(CompanionCharacter character) => character switch
    {
        CompanionCharacter.Cat => "cat",
        CompanionCharacter.Raccoon => "raccoon",
        CompanionCharacter.Labrador => "labrador",
        CompanionCharacter.Bunny => "bunny",
        _ => throw new ArgumentOutOfRangeException(nameof(character)),
    };
}
