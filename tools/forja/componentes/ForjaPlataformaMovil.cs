using UnityEngine;

// Forja: va y viene entre donde empieza y donde empieza + recorrido.
public class ForjaPlataformaMovil : MonoBehaviour
{
    public float recorridoX = 4f;
    public float recorridoY = 0f;
    public float recorridoZ = 0f;
    public float velocidad = 1f;
    private Vector3 inicio;
    private float t = 0f;

    void Start()
    {
        inicio = transform.position;
    }

    void Update()
    {
        t += Time.deltaTime * velocidad;
        float k = (Mathf.Sin(t) + 1f) * 0.5f;
        transform.position = inicio + new Vector3(recorridoX * k, recorridoY * k, recorridoZ * k);
    }
}
