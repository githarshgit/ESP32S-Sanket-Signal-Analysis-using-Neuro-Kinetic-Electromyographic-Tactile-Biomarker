
import requests

# ================= Configuration =================
API_KEY = "cb5c60883390596e28c5f4b4613c1da2"  # Your API key
CITY = "Ranchi"
COUNTRY_CODE = "IN"

# Construct the exact URL your ESP32 is using
url = f"http://api.openweathermap.org/data/2.5/weather?q={CITY},{COUNTRY_CODE}&appid={API_KEY}&units=metric"

print("Sending request to OpenWeatherMap...")
print(f"URL: {url}\n")

try:
    response = requests.get(url)
    print(f"HTTP Status Code: {response.status_code}")
    
    if response.status_code == 200:
        data = response.json()
        print("\n--- Success! Data Received ---")
        print(f"City:        {data['name']}")
        print(f"Temperature: {data['main']['temp']} °C")
        print(f"Humidity:    {data['main']['humidity']}%")
        print(f"Condition:   {data['weather'][0]['main']} ({data['weather'][0]['description']})")
    elif response.status_code == 401:
        print("\n[Error 401] Unauthorized: Your API Key is invalid or not yet activated by OpenWeatherMap.")
        print("Note: New API keys can take anywhere from 10 minutes to 2 hours to become active.")
    elif response.status_code == 404:
        print(f"\n[Error 404] Not Found: Could not find the city '{CITY}'. Check your spelling.")
    else:
        print(f"\nError Payload: {response.text}")

except Exception as e:
    print(f"Network error occurred: {e}")