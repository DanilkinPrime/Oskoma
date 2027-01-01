using System.Numerics;
using System.Reflection;
using System.Text.Json;

namespace Oskoma;

/// <summary>
/// Shows a field in the editor's Inspector and saves it in the scene.
/// Works with float, int, bool, string and Vector3. Give a range to get a slider.
/// </summary>
[AttributeUsage(AttributeTargets.Field)]
public sealed class ExportAttribute : Attribute
{
    public float Min { get; }
    public float Max { get; }
    public ExportAttribute() { }
    public ExportAttribute(float min, float max) => (Min, Max) = (min, max);
}

internal static class Exports
{
    private static IEnumerable<FieldInfo> Fields(Type type)
    {
        const BindingFlags flags = BindingFlags.Instance | BindingFlags.Public |
                                   BindingFlags.NonPublic | BindingFlags.DeclaredOnly;
        for (Type? t = type; t != null && t != typeof(Script); t = t.BaseType)
            foreach (FieldInfo field in t.GetFields(flags))
                if (field.IsDefined(typeof(ExportAttribute))) yield return field;
    }

    private static string? TypeName(Type type) =>
        type == typeof(float) ? "float" : type == typeof(int) ? "int" : type == typeof(bool) ? "bool" :
        type == typeof(string) ? "string" : type == typeof(Vector3) ? "vector3" : null;

    private static float Finite(float value) => float.IsFinite(value) ? value : 0;

    // A JSON array describing the fields, with the values written in the code.
    public static byte[] Describe(Script script)
    {
        using var stream = new MemoryStream();
        using (var json = new Utf8JsonWriter(stream))
        {
            json.WriteStartArray();
            foreach (FieldInfo field in Fields(script.GetType()))
            {
                string? type = TypeName(field.FieldType);
                if (type == null)
                {
                    Log.Info($"[Export] {field.Name}: type {field.FieldType.Name} is not supported");
                    continue;
                }
                var export = field.GetCustomAttribute<ExportAttribute>()!;
                json.WriteStartObject();
                json.WriteString("name", field.Name);
                json.WriteString("type", type);
                json.WriteNumber("min", Finite(export.Min));
                json.WriteNumber("max", Finite(export.Max));
                json.WritePropertyName("value");
                switch (field.GetValue(script))
                {
                    case float f: json.WriteNumberValue(Finite(f)); break;
                    case int i: json.WriteNumberValue(i); break;
                    case bool b: json.WriteBooleanValue(b); break;
                    case Vector3 v:
                        json.WriteStartArray();
                        json.WriteNumberValue(Finite(v.X));
                        json.WriteNumberValue(Finite(v.Y));
                        json.WriteNumberValue(Finite(v.Z));
                        json.WriteEndArray();
                        break;
                    case var other: json.WriteStringValue(other as string ?? ""); break;
                }
                json.WriteEndObject();
            }
            json.WriteEndArray();
        }
        return stream.ToArray();
    }

    // values is {"name": value}. A value that no longer fits its field is skipped.
    public static void Apply(Script script, string values)
    {
        using JsonDocument document = JsonDocument.Parse(values);
        foreach (FieldInfo field in Fields(script.GetType()))
        {
            if (!document.RootElement.TryGetProperty(field.Name, out JsonElement value)) continue;
            try
            {
                Type type = field.FieldType;
                if (type == typeof(float)) field.SetValue(script, value.GetSingle());
                else if (type == typeof(int)) field.SetValue(script, value.GetInt32());
                else if (type == typeof(bool)) field.SetValue(script, value.GetBoolean());
                else if (type == typeof(string)) field.SetValue(script, value.GetString());
                else if (type == typeof(Vector3))
                    field.SetValue(script, new Vector3(value[0].GetSingle(), value[1].GetSingle(), value[2].GetSingle()));
            }
            catch (Exception e) when (e is InvalidOperationException or FormatException or IndexOutOfRangeException)
            {
                Log.Info($"{script.GetType().Name}.{field.Name}: saved value ignored ({value})");
            }
        }
    }
}
